/* SPDX-License-Identifier: GPL-3.0-only. K0742 entertainment PCM only. */
#define _QNX_SOURCE 1
#include <sys/ioctl.h>
#include <sys/asoundlib.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "pcm_output.h"
#include "music.h"
#include "oem_player.h"

struct pcm_output {
    void *library;
    snd_pcm_t *device;
    int (*open)(snd_pcm_t **,int,int,int);
    int (*params)(snd_pcm_t *,snd_pcm_channel_params_t *);
    int (*setup)(snd_pcm_t *,snd_pcm_channel_setup_t *);
    int (*prepare)(snd_pcm_t *,int);
    ssize_t (*write)(snd_pcm_t *,const void *,size_t);
    int (*flush)(snd_pcm_t *,int);
    int (*close)(snd_pcm_t *);
    int ready;
    unsigned rate,position,read_bytes;
    uint64_t progress,fed;
    struct player *audio;
    struct pcm_output *fallback;
    uint64_t quiet_at;unsigned quiet_left; /* over the air: silence we may still put in, ms */
};

void pcm_close_media(struct pcm_output *o)
{
    if (!o) return;
    if(o->audio)player_stop(o->audio);
    if(o->fallback)pcm_close_media(o->fallback);
    if (o->device) {
        if (o->ready) o->flush(o->device,SND_PCM_CHANNEL_PLAYBACK);
        o->close(o->device);
    }
    if (o->library) dlclose(o->library);
    free(o);
}

static struct pcm_output *direct_open(unsigned rate,unsigned *fragment)
{
    snd_pcm_channel_params_t p;
    snd_pcm_channel_setup_t actual;
    struct pcm_output *o=calloc(1,sizeof *o);
    const char *stage="library";
    int rc=-1;
    if (!o) return NULL;
    o->library=dlopen("/usr/lib/libasound.so.2",RTLD_NOW|RTLD_LOCAL);
    if (!o->library) goto failed;
#define BIND(member,name) do { \
    void *fn=dlsym(o->library,name); stage=name; \
    if (!fn || sizeof fn!=sizeof o->member) goto failed; \
    memcpy(&o->member,&fn,sizeof fn); \
} while(0)
    BIND(open,"snd_pcm_open");
    BIND(params,"snd_pcm_plugin_params");
    BIND(setup,"snd_pcm_plugin_setup");
    BIND(prepare,"snd_pcm_plugin_prepare");
    BIND(write,"snd_pcm_plugin_write");
    BIND(flush,"snd_pcm_plugin_flush");
    BIND(close,"snd_pcm_close");
#undef BIND
    stage="open";
    rc=o->open(&o->device,0,0,SND_PCM_OPEN_PLAYBACK|SND_PCM_OPEN_NONBLOCK);
    if (rc<0) { o->device=NULL; goto failed; }
    memset(&p,0,sizeof p);
    p.channel=SND_PCM_CHANNEL_PLAYBACK;
    p.mode=SND_PCM_MODE_BLOCK;
    p.start_mode=SND_PCM_START_DATA;
    p.stop_mode=SND_PCM_STOP_STOP;
    p.format.format=SND_PCM_SFMT_S16_LE;
    p.format.rate=rate;
    p.format.voices=2;
    p.format.interleave=1;
    p.buf.block.frag_size=1024;
    p.buf.block.frags_min=1;
    p.buf.block.frags_max=4;
    stage="params";
    rc=o->params(o->device,&p);
    if (rc<0) goto failed;
    memset(&actual,0,sizeof actual);
    actual.channel=p.channel;
    stage="setup";
    rc=o->setup(o->device,&actual);
    if (rc<0 || actual.buf.block.frag_size<4 || actual.buf.block.frag_size>8192 ||
        actual.buf.block.frag_size%4 || actual.format.voices!=2 || actual.format.rate!=(int)rate ||
        actual.format.format!=SND_PCM_SFMT_S16_LE || !actual.format.interleave) goto failed;
    stage="prepare";
    rc=o->prepare(o->device,p.channel);
    if (rc<0) goto failed;
    o->ready=1;
    *fragment=(unsigned)actual.buf.block.frag_size;
    printf("av_pcm=ready card=0 device=0 rate=%u fragment=%u\n",rate,*fragment);
    return o;
failed:
    printf("av_pcm=failed stage=%s rc=%d rate=%u\n",stage,rc,rate);
    pcm_close_media(o);
    return NULL;
}

struct pcm_output *pcm_open_media(unsigned rate,unsigned *fragment){
 if(!fragment||(rate!=48000&&rate!=44100))return NULL;
 if(player_stuck()>=2){puts("av_pcm=waiting_for_media_server");return NULL;} /* more helpers would only hang as well */
 /* The direct device accepts samples on this car but stays silent (tone-0/1,
  * 2026-12-24): only sound that goes through io-media's mixer is heard. */
 {
  struct pcm_output *o=calloc(1,sizeof *o);
  if(o&&(o->audio=player_audio_start(rate,0))){
   o->rate=rate;o->progress=o->fed=player_clock();*fragment=1024;
   printf("av_pcm=mixer output=TDM1_20_SAD rate=%u\n",rate);
   return o;
  }
  free(o);puts("av_pcm=mixer_unavailable");
 }
 return direct_open(rate,fragment);
}

/* 0 while the mixer plays on; kept up to date in a pause too */
static int mixer_check(struct pcm_output *o,uint64_t now)
{
    unsigned ms,read_bytes;
    int dead=player_status(o->audio,&ms,&read_bytes);
    if(ms>o->position&&read_bytes>0){
        if(!o->position)printf("wired_music=mixer_progress ms=%u bytes=%u\n",ms,read_bytes);
        o->position=ms;o->progress=now;
    }
    if(read_bytes>o->read_bytes&&!o->read_bytes)puts("wired_music=mixer_read");
    o->read_bytes=read_bytes;
    if(!dead&&now>=o->progress&&now-o->progress<4000)return 0;
    printf("wired_music=mixer_stopped dead=%d bytes=%u ms=%u\n",dead,read_bytes,ms);
    return -1;
}
/* The mixer waits for whole reads, so a paused song would starve and end it.
 * After a short gap, keep feeding silence at the pace of real time. */
void pcm_idle_media(struct pcm_output *o)
{
    static const unsigned char quiet[4096];
    uint64_t now=player_clock();
    unsigned bytes;
    if(!o||!o->audio||now<o->fed||now-o->fed<100)return;
    if(mixer_check(o,now))return;    /* the next write reports it */
    if(now-o->fed>500)o->fed=now-500;
    bytes=(unsigned)(now-o->fed)*(o->rate/100)/10*4;
    if(player_audio_level(o->audio)<160000)
        while(bytes){
            unsigned n=bytes>sizeof quiet?(unsigned)sizeof quiet:bytes;
            if(player_audio_write(o->audio,quiet,n)<=0)break;
            bytes-=n;
        }
    o->fed=now;
}
/* Over the air, when our own store is empty: silence only when the player is about to run out. Returns the bytes put in: a gap to hear. */
unsigned pcm_idle_air(struct pcm_output *o)
{
    static const unsigned char quiet[4096];
    unsigned n,all;uint64_t now=player_clock();
    if(!o)return 0;
    if(!o->audio){pcm_idle_media(o);return 0;}
    if(mixer_check(o,now))return 0;          /* the next write reports it */
    /* whatever the player says about its position: never more silence than time goes by, beyond one of its blocks */
    if(!o->quiet_at)o->quiet_left=400;
    else if((o->quiet_left+=(unsigned)(now-o->quiet_at))>400)o->quiet_left=400;
    o->quiet_at=now;
    n=player_audio_quiet(o->audio);if(n>o->quiet_left*(o->rate/250))return 0;
    o->quiet_left-=n/(o->rate/250);
    for(all=n;n;){
        unsigned k=n>sizeof quiet?(unsigned)sizeof quiet:n;
        if(player_audio_write(o->audio,quiet,k)<=0)break;
        n-=k;
    }
    if(all)o->fed=now;
    return all-n;
}
/* not 0: the player ended or stands still; for a caller that has nothing to write just now */
int pcm_dead_media(struct pcm_output *o){return o&&o->audio&&mixer_check(o,player_clock());}
/* bytes given to the mixer that it has not read yet */
unsigned pcm_level_media(struct pcm_output *o){return o->audio?player_audio_level(o->audio):0;}
int pcm_write_media(struct pcm_output *o,const void *data,size_t n)
{
    ssize_t rc;
    if(o->audio){
        uint64_t now=player_clock();
        /* An error makes the caller open a new mixer stream; the direct device
         * would swallow the music silently on this car. */
        if(mixer_check(o,now))return -1;
        rc=player_audio_write(o->audio,data,n);
        if(rc>0)o->fed=now;
        return (int)rc;
    }
    if(o->fallback)return pcm_write_media(o->fallback,data,n);
    errno=0;
    rc=o->write(o->device,data,n);
    if (rc>=0) return (int)rc;
    if (rc==-EAGAIN || errno==EAGAIN || errno==EINTR) return 0;
    if (rc==-EPIPE || errno==EPIPE) {
        if (o->prepare(o->device,SND_PCM_CHANNEL_PLAYBACK)>=0) return 0;
    }
    printf("av_pcm_write_error=%ld errno=%d\n",(long)rc,errno);
    return -1;
}

/* Short, quiet 500 Hz tone, with 10 ms fades. Runs in a separate process. */
static int direct_tone(void)
{
    unsigned fragment=0,at=0,sent=0,i,tries;
    struct pcm_output *o=direct_open(48000,&fragment);
    short block[4096];
    struct timespec pause={0,2000000L};
    int rc=1;
    if (!o) return 2;
    for (tries=0; tries<800 && at<24000; ++tries) {
        if (!sent) {
            for (i=0;i<fragment/4;++i) {
                int t=(int)(at+i),phase=t%96;
                int gain=t<480?t:(t<23520?480:(t<24000?24000-t:0));
                int level=(phase<48?phase-24:72-phase)*40*gain/480;
                block[i*2]=block[i*2+1]=(short)level;
            }
        }
        rc=pcm_write_media(o,(unsigned char *)block+sent,fragment-sent);
        if (rc<0 || (unsigned)rc>fragment-sent) break;
        sent+=(unsigned)rc;
        if (sent==fragment) { at+=fragment/4; sent=0; }
        else nanosleep(&pause,NULL);
    }
    pause.tv_nsec=180000000L;
    nanosleep(&pause,NULL);
    pcm_close_media(o);
    printf("speaker_check=local frames_submitted=%u audible=observe\n",at);
    return at>=24000?0:3;
}

int mmi_speaker_check(void){
 struct player *a=player_audio_start(48000,1);
 unsigned ms=0,read_bytes=0,i;
 struct timespec tick={0,20000000L};
 int ok=0;
 if(a){
  for(i=0;i<200;i++){
   int done=player_status(a,&ms,&read_bytes);
   if(read_bytes>=288000&&ms>=1250){ok=1;break;}
   if(done)break;
   nanosleep(&tick,NULL);
  }
  printf("speaker_check=mixer output=TDM1_20_SAD bytes=%u position_ms=%u progress=%d audible=observe\n",read_bytes,ms,ok);
  player_stop(a);
  if(ok)return 0;
 }
 puts("speaker_check=mixer_unconfirmed fallback=direct_pcm");
 return direct_tone();
}

/* Live music path without a phone: 440 Hz for 4 s, a 3 s pause as when a song
 * is paused, then 660 Hz for 4 s, written in real time in RTP-sized pieces. */
int mmi_music_check(void){
 unsigned fragment=0,at=0,i;int rc=0;short block[256*2];
 struct pcm_output *o=pcm_open_media(44100,&fragment);
 struct timespec tick={0,2000000L};uint64_t start,now;
 if(!o)return 2;
 start=player_clock();
 while(at<11u*44100u){
  now=player_clock();
  if((uint64_t)at*1000/44100>now-start+150){nanosleep(&tick,NULL);continue;}
  if(at>=4u*44100u&&at<7u*44100u){
   pcm_idle_media(o);at=(unsigned)((now-start)*441/10)+150u*441u/10u;nanosleep(&tick,NULL);continue;
  }
  for(i=0;i<256;i++){
   unsigned p=(at+i)*(at<7u*44100u?440u:660u)%44100u;
   int v=p<22050?(int)p-11025:33075-(int)p;
   block[i*2]=block[i*2+1]=(short)(v/4);
  }
  rc=pcm_write_media(o,block,sizeof block);
  if(rc<0)break;
  if(!rc){nanosleep(&tick,NULL);continue;}
  at+=256;
 }
 for(i=0;i<500;i++){pcm_idle_media(o);nanosleep(&tick,NULL);}
 printf("music_check=%s frames=%u position_ms=%u mixer=%d\n",rc<0?"failed":"done",at,o->position,o->audio!=NULL);
 rc=rc<0||!o->audio||o->position<9000;
 pcm_close_media(o);return rc;
}
