/* SPDX-License-Identifier: GPL-3.0-only
 * The car's microphones for calls and Siri.
 *
 * The capture device and its channels are the unit's own (its phone settings,
 * pss.cfg): 8 channels, 11025 Hz, 16 bit; counted from 1, channel 6 is the
 * driver's microphone, 5 the passenger's, 1 what the speakers play. The echo
 * and noise cancelling is the unit's libsse with its own hands-free tuning, set
 * up in the order the unit's phone service does it. Nothing of either is
 * copied: both are loaded from the unit. */
#include "mic.h"
#include <sys/asoundlib.h>
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "mic_filter.h"
#define IN_RATE 11025
#define IN_CH 8
#define BLOCK 96
#define RING 32768u                 /* samples, a power of two */
#define FRAGS 16                    /* fragments of room asked of the driver (the unit's own service: 1) */
#define TAPS 16
#define PHASES 128

struct sse_tuning { unsigned short count,pad; void *data[3]; unsigned size[3]; };
struct sse_io { int mics,recvs; short **mic,**recv; void *events; };
struct cleaner {
    void *lib,*h,*mem;struct sse_tuning t;char result[4096];
    int (*create)(void **,void *),(*init)(struct sse_tuning *,void *,void **,void *);
    int (*text)(void *,const char *,const char *),(*data)(void *,int,int,int,void *);
    int (*process)(void *,struct sse_io *,short **,short **,short **),(*deinit)(void **,void **);
};
struct source {
    void *lib;snd_pcm_t *dev;FILE *file;const volatile unsigned *waiting;struct timespec at;unsigned fill;
    unsigned char buf[8192];unsigned frag;
    /* what happened to the device: fragments read, stalls looked at, restarts, lines said */
    struct timespec began;long gap_ms;unsigned got,stalls,restarts,said,silent,failed;int last_state,last_err;struct timespec heard;
    int (*open_name)(snd_pcm_t **,const char *,int),(*close)(snd_pcm_t *);
    int (*params)(snd_pcm_t *,snd_pcm_channel_params_t *),(*setup)(snd_pcm_t *,snd_pcm_channel_setup_t *);
    int (*prepare)(snd_pcm_t *,int),(*go)(snd_pcm_t *);
    int (*status)(snd_pcm_t *,snd_pcm_channel_status_t *),(*flush)(snd_pcm_t *,int);
    ssize_t (*read)(snd_pcm_t *,void *,size_t);
};
struct mmi_mic {
    pthread_t thread;pthread_mutex_t lock;volatile int stop;
    unsigned rate,head,used,lost;short ring[RING];
    struct cleaner c;struct source s;
    int hist[TAPS];unsigned pos;
    FILE *raw,*clean;unsigned blocks;int peak;
    unsigned long clean_us,clean_max;   /* time spent in the unit's noise cancelling */
};

static long since_us(const struct timespec *t)
{
    struct timespec n;clock_gettime(CLOCK_MONOTONIC,&n);
    return (long)(n.tv_sec-t->tv_sec)*1000000L+(n.tv_nsec-t->tv_nsec)/1000L;
}
static void nap(int ms){struct timespec t;t.tv_sec=ms/1000;t.tv_nsec=(ms%1000)*1000000L;nanosleep(&t,NULL);}
static int bind_fn(void *lib,const char *name,void *into){void *f=dlsym(lib,name);if(!f){printf("microphone=missing_function name=%s\n",name);return -1;}memcpy(into,&f,sizeof f);return 0;}

static int cleaner_open(struct cleaner *c)
{
    static const char *files[]={"/usr/data/AudiMMI3Gplus_sse_hf.bsd","/mnt/efs-system/pss/pssbss/usr/data/AudiMMI3Gplus_sse_hf.bsd"};
    static const char *opts[][2]={{"sse_RECVInputMask","sseInput0"},{"sse_BFSwitchDR","sseOn"},{"sse_AECSwitch","sseOn"},
        {"sse_RAESwitch","sseOn"},{"sse_NRSwitch","sseOn"},{"sse_PESTSwitch","sseDisabled"}};
    short v;unsigned i;long n;FILE *f=NULL;int rc;
    c->lib=dlopen("/usr/lib/libsse.so",RTLD_NOW|RTLD_LOCAL);
    if(!c->lib)c->lib=dlopen("libsse.so",RTLD_NOW|RTLD_LOCAL);
    if(!c->lib){puts("microphone_cleaning=unavailable");return -1;}
    if(bind_fn(c->lib,"sseCreate",&c->create)||bind_fn(c->lib,"sseInitialize",&c->init)||bind_fn(c->lib,"sseSetDataString",&c->text)||
       bind_fn(c->lib,"sseSetData",&c->data)||bind_fn(c->lib,"sseProcess",&c->process)||bind_fn(c->lib,"sseDeInit",&c->deinit))return -1;
    for(i=0;i<2&&!f;i++)f=fopen(files[i],"rb");
    if(!f){puts("microphone_cleaning=no_tuning_file");return -1;}
    fseek(f,0,SEEK_END);n=ftell(f);fseek(f,0,SEEK_SET);
    if(n<64||n>65536||!(c->t.data[0]=malloc((size_t)n))||fread(c->t.data[0],1,(size_t)n,f)!=(size_t)n){fclose(f);return -1;}
    fclose(f);c->t.size[0]=(unsigned)n;c->t.count=1;
    if((rc=c->create(&c->h,c->result))||!c->h){printf("microphone_cleaning=create rc=%d\n",rc);return -1;}
    rc=c->text(c->h,"sse_OpMode","sseHandsFree");
    v=2;rc|=c->data(c->h,3,-1,2,&v);v=BLOCK;rc|=c->data(c->h,30,-1,2,&v);v=IN_RATE;rc|=c->data(c->h,31,-1,2,&v);
    for(i=0;i<sizeof opts/sizeof *opts;i++)rc|=c->text(c->h,opts[i][0],opts[i][1]);
    if(!rc)rc=c->init(&c->t,c->h,&c->mem,c->result);
    printf("microphone_cleaning=%s rc=%d\n",rc?"failed":"ready",rc);
    return rc?-1:0;
}
static void cleaner_close(struct cleaner *c)
{
    if(c->h&&c->deinit)c->deinit(&c->h,&c->mem);
    free(c->t.data[0]);
    /* the library stays loaded: it may keep state of its own */
}

static int source_ask(struct source *s,int frags,int special,int *why)
{
    snd_pcm_channel_params_t p;int rc;
    memset(&p,0,sizeof p);
    p.channel=SND_PCM_CHANNEL_CAPTURE;p.mode=SND_PCM_MODE_BLOCK;
    p.start_mode=SND_PCM_START_DATA;p.stop_mode=SND_PCM_STOP_STOP;p.format.special=special;
    p.format.format=SND_PCM_SFMT_S16_LE;p.format.rate=IN_RATE;p.format.voices=IN_CH;p.format.interleave=1;
    p.buf.block.frag_size=128*IN_CH*2;p.buf.block.frags_min=1;p.buf.block.frags_max=frags;
    rc=s->params(s->dev,&p);*why=(int)p.why_failed;
    return rc;
}
/* MMI_MIC_FILE stands in for the device at the desk: 16 bit, 11025 Hz, three
 * channels (driver, passenger, speakers), played at its own speed. */
static int source_open(struct source *s)
{
    static const int tries[4][2]={{FRAGS,0x201},{4,0x201},{1,0x201},{1,0}};
    snd_pcm_channel_setup_t a;const char *file=getenv("MMI_MIC_FILE"),*lib=getenv("MMI_MIC_LIB"),*e,*stage="library";
    int rc=-1,why=0,first=0;unsigned i;void *f;
    if(file&&*file){
        s->file=fopen(file,"rb");printf("microphone=file opened=%d\n",s->file!=NULL);
        clock_gettime(CLOCK_REALTIME,&s->at);return s->file?0:-1;
    }
    /* MMI_MIC_LIB: a stand-in for the unit's sound library, at the desk */
    s->lib=dlopen(lib&&*lib?lib:"/usr/lib/libasound.so.2",RTLD_NOW|RTLD_LOCAL);
    if(!s->lib||bind_fn(s->lib,"snd_pcm_open_name",&s->open_name)||bind_fn(s->lib,"snd_pcm_close",&s->close)||
       bind_fn(s->lib,"snd_pcm_plugin_params",&s->params)||bind_fn(s->lib,"snd_pcm_plugin_setup",&s->setup)||
       bind_fn(s->lib,"snd_pcm_plugin_prepare",&s->prepare)||bind_fn(s->lib,"snd_pcm_capture_go",&s->go)||
       bind_fn(s->lib,"snd_pcm_plugin_read",&s->read))goto failed;
    /* these two may be missing: then we go by the errors alone */
    f=dlsym(s->lib,"snd_pcm_plugin_status");memcpy(&s->status,&f,sizeof f);
    f=dlsym(s->lib,"snd_pcm_plugin_flush");memcpy(&s->flush,&f,sizeof f);
    stage="open";rc=s->open_name(&s->dev,"MicINRefBTNad",SND_PCM_OPEN_CAPTURE|SND_PCM_OPEN_NONBLOCK);
    if(rc<0){s->dev=NULL;goto failed;}
    /* What the unit's own phone service asks for, but with more than its one
     * fragment (11.6 ms) of room, so that one late read does not stop the
     * driver; then exactly its values. MMI_MIC_FRAGS=1 goes straight to those. */
    e=getenv("MMI_MIC_FRAGS");if(e&&!strcmp(e,"1"))first=2;
    stage="params";
    for(i=first;i<4;i++){
        if((rc=source_ask(s,tries[i][0],tries[i][1],&why))>=0)break;
        printf("microphone=params_refused rc=%d why=%d frags=%d special=%#x\n",rc,why,tries[i][0],tries[i][1]);
    }
    if(rc<0)goto failed;
    stage="prepare";if((rc=s->prepare(s->dev,SND_PCM_CHANNEL_CAPTURE))<0)goto failed;
    memset(&a,0,sizeof a);a.channel=SND_PCM_CHANNEL_CAPTURE;
    stage="setup";if((rc=s->setup(s->dev,&a))<0)goto failed;
    s->frag=(unsigned)a.buf.block.frag_size;
    printf("microphone=device rate=%d channels=%d fragment=%u interleaved=%d frags=%d\n",(int)a.format.rate,(int)a.format.voices,s->frag,(int)a.format.interleave,(int)a.buf.block.frags_max);
    if(a.format.rate!=IN_RATE||a.format.voices!=IN_CH||!a.format.interleave||!s->frag||s->frag>sizeof s->buf/2){rc=-1;goto failed;}
    stage="go";if((rc=s->go(s->dev))<0)goto failed;
    clock_gettime(CLOCK_MONOTONIC,&s->began);
    clock_gettime(CLOCK_MONOTONIC,&s->heard);
    return 0;
failed:
    printf("microphone=unavailable stage=%s rc=%d\n",stage,rc);
    return -1;
}
static void source_close(struct source *s){if(s->file)fclose(s->file);if(s->dev)s->close(s->dev);if(s->lib)dlclose(s->lib);}

/* The device gave an error, or nothing for a while: ask what state it is in.
 * A late read stops it (overrun) and only preparing it again starts it; the
 * unit's library then gives 0 bytes for ever, which looks like "nothing yet".
 * 0 = carry on, -1 = it cannot be started again. */
static int source_state(struct source *s,int err)
{
    snd_pcm_channel_status_t st;int have=0,state=-1,rc;
    memset(&st,0,sizeof st);st.channel=SND_PCM_CHANNEL_CAPTURE;
    if(s->status&&s->status(s->dev,&st)>=0){have=1;state=(int)st.status;}
    s->stalls++;
    /* the first few, and whenever it is a different story */
    if(s->said<3||(s->said<12&&(state!=s->last_state||err!=s->last_err))){
        s->said++;s->last_state=state;s->last_err=err;
        printf("microphone=stall n=%u errno=%d status=%d frag=%d count=%d overrun=%d scount=%u fragments=%u\n",s->stalls,err,state,
               have?(int)st.frag:-1,have?(int)st.count:-1,have?(int)st.overrun:-1,have?(unsigned)st.scount:0,s->got);
    }
    clock_gettime(CLOCK_MONOTONIC,&s->heard);
    /* running and no error, only silent: wait a second before disturbing it */
    if(have&&state==SND_PCM_STATUS_RUNNING&&(!err||err==EAGAIN)&&++s->silent<10)return 0;
    s->silent=0;
    /* a running channel has to be stopped before it can be prepared again */
    if(have&&state==SND_PCM_STATUS_RUNNING&&s->flush){
        rc=s->flush(s->dev,SND_PCM_CHANNEL_CAPTURE);
        if(s->restarts<3)printf("microphone=silent_running flush=%d\n",rc);
    }
    if((rc=s->prepare(s->dev,SND_PCM_CHANNEL_CAPTURE))<0){
        if(s->failed<3)printf("microphone=prepare_refused rc=%d status=%d\n",rc,state);
        if(++s->failed<20)return 0;
        puts("microphone=restart_failed");return -1;
    }
    rc=s->go(s->dev);
    s->failed=0;s->restarts++;
    if(s->restarts<=6)printf("microphone=restart n=%u status=%d go=%d\n",s->restarts,state,rc);
    return 0;
}
/* One fragment from the device: 1 = got it, 0 = nothing now, -1 = lost. */
static int source_pull(struct source *s,FILE *raw)
{
    ssize_t n;int err;long quiet;
    errno=0;
    n=s->read(s->dev,s->buf+s->fill,s->frag);
    if(n>0){
        if(raw)fwrite(s->buf+s->fill,1,(size_t)n,raw);
        long gap=since_us(&s->heard)/1000;if(s->got&&gap>s->gap_ms)s->gap_ms=gap;
        s->fill+=(unsigned)n;s->got++;s->silent=0;
        clock_gettime(CLOCK_MONOTONIC,&s->heard);
        return 1;
    }
    /* the unit's library gives 0 and the reason in errno; its plain read gives the reason negated */
    err=n<0?(int)-n:errno;
    quiet=since_us(&s->heard)/1000;
    if(err&&err!=EAGAIN?quiet<10:quiet<100)return 0;
    return source_state(s,err);
}
/* One block: driver, passenger, speakers. 1 = got it, 0 = nothing yet. */
static int source_read(struct source *s,short *a,short *b,short *r,FILE *raw)
{
    unsigned i;
    if(s->file){
        short in[BLOCK*3];struct timespec now;long late;
        clock_gettime(CLOCK_REALTIME,&now);
        late=(now.tv_sec-s->at.tv_sec)*1000000L+(now.tv_nsec-s->at.tv_nsec)/1000;
        /* the emulator's clock is not real time: there, follow the sender instead */
        if(s->waiting){if(*s->waiting>4096)return 0;}
        else if(late<BLOCK*1000000L/IN_RATE)return 0;
        s->at.tv_nsec+=BLOCK*(1000000000L/IN_RATE);if(s->at.tv_nsec>=1000000000L){s->at.tv_sec++;s->at.tv_nsec-=1000000000L;}
        if(fread(in,6,BLOCK,s->file)!=BLOCK){rewind(s->file);memset(in,0,sizeof in);}
        for(i=0;i<BLOCK;i++){a[i]=in[i*3];b[i]=in[i*3+1];r[i]=in[i*3+2];}
        return 1;
    }
    /* Everything the device has now, each time: with one fragment of room in
     * the driver, a fragment left there while two blocks are worked on is lost. */
    while(s->fill+s->frag<=sizeof s->buf){
        int got=source_pull(s,raw);
        if(got<0)return -1;
        if(!got)break;
    }
    if(s->fill<BLOCK*IN_CH*2)return 0;
    for(i=0;i<BLOCK;i++){short f[IN_CH];memcpy(f,s->buf+i*IN_CH*2,sizeof f);a[i]=f[5];b[i]=f[4];r[i]=f[0];}
    s->fill-=BLOCK*IN_CH*2;memmove(s->buf,s->buf+BLOCK*IN_CH*2,s->fill);
    return 1;
}

static void deliver(struct mmi_mic *m,const short *in)
{
    short out[BLOCK*5+8];unsigned i,k,n=0;const unsigned scale=((unsigned)PHASES<<16)/m->rate;
    for(i=0;i<BLOCK;i++){
        memmove(m->hist,m->hist+1,sizeof m->hist-sizeof *m->hist);m->hist[TAPS-1]=in[i];
        while(m->pos<m->rate){      /* position in 1/rate of an input sample: exact */
            const short *c=mic_filter[(m->pos*scale)>>16];int v=0;
            for(k=0;k<TAPS;k++)v+=c[k]*m->hist[k]/4;
            if(n<sizeof out/sizeof *out)out[n++]=(short)((v/=8192)>32767?32767:v<-32768?-32768:v);
            m->pos+=IN_RATE;
        }
        m->pos-=m->rate;
    }
    pthread_mutex_lock(&m->lock);
    for(i=0;i<n;i++){
        if(m->used==RING){m->head=(m->head+1)&(RING-1);m->used--;m->lost++;}
        m->ring[(m->head+m->used++)&(RING-1)]=out[i];
    }
    pthread_mutex_unlock(&m->lock);
}
/* The reader must not wait behind the picture's work: a little above the
 * program's other threads, only while the real device is read. */
static void hurry(void)
{
    struct sched_param sp;int policy;
    if(pthread_getschedparam(pthread_self(),&policy,&sp))return;
    sp.sched_priority+=2;
    if(pthread_setschedparam(pthread_self(),policy,&sp))puts("microphone_priority=unchanged");
    else printf("microphone_priority=%d\n",(int)sp.sched_priority);
}
static void summary(const struct mmi_mic *m)
{
    if(!m->s.dev)return;
    printf("microphone=summary fragments=%u stalls=%u restarts=%u heard_ms=%lu of_ms=%ld gap_max_ms=%ld clean_avg_us=%lu clean_max_us=%lu\n",m->s.got,m->s.stalls,m->s.restarts,
           (unsigned long)m->blocks*BLOCK*1000UL/IN_RATE,since_us(&m->s.began)/1000,m->s.gap_ms,
           m->blocks?m->clean_us/m->blocks:0,m->clean_max);
}
static void *run(void *v)
{
    struct mmi_mic *m=v;short a[BLOCK],b[BLOCK],r[BLOCK],o[BLOCK],x[BLOCK];
    short *mic[2]={a,b},*ref[1]={r},*mo[1]={o},*ro[1]={x};struct sse_io io={1,1,mo,ro,NULL};int clean,rc,i;unsigned bad=0;
    clean=!cleaner_open(&m->c);
    if(getenv("MMI_MIC_DEMAND"))m->s.waiting=&m->used;
    if(source_open(&m->s)){m->stop=1;return NULL;}
    if(m->s.dev)hurry();
    while(!m->stop){
        rc=source_read(&m->s,a,b,r,m->raw);
        if(rc<0){puts("microphone=lost");break;}
        if(!rc){nap(3);continue;}
        memcpy(o,a,sizeof o);
        if(clean){
            struct timespec t0;unsigned long us;
            clock_gettime(CLOCK_MONOTONIC,&t0);
            rc=m->c.process(m->c.h,&io,mic,ref,ref);
            us=(unsigned long)since_us(&t0);m->clean_us+=us;if(us>m->clean_max)m->clean_max=us;
            if(rc){if(!bad++)printf("microphone_cleaning=error rc=%d\n",rc);memcpy(o,a,sizeof o);}
        }
        for(i=0;i<BLOCK;i++)if(abs(o[i])>m->peak)m->peak=abs(o[i]);
        if(!m->blocks++)puts("microphone=first_block");
        if(m->clean)fwrite(o,2,BLOCK,m->clean);
        deliver(m,o);
    }
    return NULL;
}
struct mmi_mic *mmi_mic_open(unsigned rate)
{
    struct mmi_mic *m;
    if(rate<IN_RATE||rate>48000||!(m=calloc(1,sizeof *m)))return NULL;
    m->rate=rate;pthread_mutex_init(&m->lock,NULL);
    if(pthread_create(&m->thread,NULL,run,m)){free(m);return NULL;}
    return m;
}
int mmi_mic_take(struct mmi_mic *m,short *out,unsigned n)
{
    unsigned i;int ok=0;
    if(!m)return 0;
    pthread_mutex_lock(&m->lock);
    if(m->used>=n){for(i=0;i<n;i++)out[i]=m->ring[(m->head+i)&(RING-1)];m->head=(m->head+n)&(RING-1);m->used-=n;ok=1;}
    pthread_mutex_unlock(&m->lock);
    return ok;
}
void mmi_mic_close(struct mmi_mic *m)
{
    if(!m)return;
    m->stop=1;pthread_join(m->thread,NULL);
    summary(m);
    printf("microphone=closed blocks=%u peak=%d lost=%u\n",m->blocks,m->peak,m->lost);
    source_close(&m->s);cleaner_close(&m->c);pthread_mutex_destroy(&m->lock);
    memset(m->ring,0,sizeof m->ring);free(m);
}
int mmi_mic_check(const char *folder,unsigned seconds)
{
    char name[300];struct mmi_mic *m;unsigned i,blocks;int peak;
    if(!folder||strlen(folder)>250||!(m=calloc(1,sizeof *m)))return 1;
    m->rate=44100;pthread_mutex_init(&m->lock,NULL);
    sprintf(name,"%s/mic-all.raw",folder);m->raw=fopen(name,"wb");
    sprintf(name,"%s/mic-clean.raw",folder);m->clean=fopen(name,"wb");
    if(pthread_create(&m->thread,NULL,run,m)){free(m);return 1;}
    for(i=0;i<seconds*10&&!m->stop;i++)nap(100);
    m->stop=1;pthread_join(m->thread,NULL);
    if(m->raw)fclose(m->raw);
    if(m->clean)fclose(m->clean);
    m->raw=m->clean=NULL;blocks=m->blocks;peak=m->peak;summary(m);
    source_close(&m->s);cleaner_close(&m->c);free(m);
    printf("MIC_CHECK=%s blocks=%u peak=%d\n",blocks?"recorded":"nothing",blocks,peak);
    return blocks?0:1;
}
