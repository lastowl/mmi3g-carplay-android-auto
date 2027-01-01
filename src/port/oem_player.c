/* SPDX-License-Identifier: GPL-3.0-only
 * QNX 6.3 SH. Private per-stream graph and read-only, seekable RAM resource.
 * io-media ABI reference: rivit98/audi-MMI-tools 2dec934, src/common/iom.h.
 * Never block the USB event loop waiting for the media server.
 */
#define _QNX_SOURCE 1
#define _POSIX_C_SOURCE 200112L
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/resmgr.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/uio.h>
#include <devctl.h>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "movie.h"
#include "audio_ring.h"
#include "air_hold.h"
#include "oem_player.h"
#include <spawn.h>
#include <sys/stat.h>
#define RING 12
#define BARRIER() __asm__ __volatile__("":::"memory")
struct player{
 pid_t child,owner;unsigned magic,probe;volatile unsigned ready;
 unsigned audio,tone,rate,low_delay;
 struct audio_ring ring;
 volatile unsigned want,want_at,position_at; /* where the waiting read ends, since when; when the position was told (ms) */
 volatile unsigned published,consumed,position,stop;
 unsigned char header[HEADER],slots[RING][SLOT];
};
static struct player *shared;
static char url[96];
uint64_t player_clock(void){
 struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
 return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static void die(const char *stage,int rc){
 fprintf(stderr,"oem_worker_error=%s rc=%d\n",stage,rc);_exit(1);
}
/* Before giving up on an end or error event: the event itself, the media
 * server's error record and what it knows about the picture. Log only. */
static void hexline(const char *name,int rc,const unsigned char *p,unsigned n){
 char h[2*72+1];unsigned i;if(n>72)n=72;
 for(i=0;i<n;i++)sprintf(h+2*i,"%02x",p[i]);h[2*n]=0;
 fprintf(stderr,"%s rc=%d bytes=%s\n",name,rc,h);
}
static void event_note(int fd,const unsigned char *e,unsigned len,unsigned type){
 unsigned char b[72];int rc;
 fprintf(stderr,"oem_event type=%u len=%u audio=%d\n",type,len,shared->audio);
 hexline("oem_event_data",0,e,len);
 memset(b,0,sizeof b);rc=devctl(fd,0x40100f11,b,16,NULL);hexline("oem_error_info",rc,b,16);
 if(shared->audio)return;
 memset(b,0,sizeof b);rc=devctl(fd,0x40440fa3,b,0x44,NULL);hexline("oem_video_info",rc,b,0x44);
 memset(b,0,sizeof b);rc=devctl(fd,0x400c0fa1,b,12,NULL);hexline("oem_video_status",rc,b,12);
}
static void delay_ms(unsigned ms){
 struct timespec t={0,0};t.tv_nsec=ms*1000000;nanosleep(&t,NULL);
}
/* Exactly one writer and one reader on single-core SH. Publish aligned
 * sequence words after copies. The producer never overwrites unread slots. */
int player_push(struct player *p,const unsigned char *s,size_t n){
 unsigned j=p->published;
 if(j>=COUNT||j-p->consumed>=RING)return -1;
 if(movie_slot(p->slots[j%RING],s,n))return -1;
 BARRIER();p->published=j+1;return 0;
}
static int read_movie(resmgr_context_t *c,io_read_t *msg,iofunc_ocb_t *ocb){
 unsigned kind=msg->i.xtype&_IO_XTYPE_MASK,at,j,n,skip,limit,waited=0;
 int rc=iofunc_read_verify(c,msg,ocb,NULL);
 int64_t off=ocb->offset;
 const unsigned char *src;
 static unsigned char reply[SLOT];
 if(rc)return rc;
 if(kind==_IO_XTYPE_OFFSET)off=((struct _xtype_offset *)(&msg->i+1))->offset;
 else if(kind!=_IO_XTYPE_NONE)return ENOSYS;
 if(off<0)return EINVAL;
 if(shared->stop)return EIO; /* ending: the media server must not wait for us */
 if(off>=MOVIE_LENGTH||!msg->i.nbytes){_IO_SET_READ_NBYTES(c,0);return _RESMGR_NPARTS(0);}
 at=(unsigned)off;n=msg->i.nbytes;
 if(shared->audio){
  int got;
  if(n>sizeof reply)n=sizeof reply;
  /* On the car a short WAV read ends the playback: answer only whole reads. */
  while(!audio_whole(&shared->ring,at,n)||(got=audio_read(&shared->ring,at,reply,n))==-2){
   {unsigned e=at<AUDIO_HEAD?n>AUDIO_HEAD-at?n-(AUDIO_HEAD-at):0:at-AUDIO_HEAD+n;if(!waited)shared->want_at=(unsigned)player_clock();shared->want=e;}
   if(shared->stop||waited++>=500)return EIO;
   delay_ms(4);
  }
  shared->want=0;
  if(got<0)return EIO;
  if(MsgReply(c->rcvid,got,reply,got)==0&&kind==_IO_XTYPE_NONE)ocb->offset=off+got;
  return _RESMGR_NOREPLY;
 }
 if(at<HEADER){
  limit=HEADER-at;src=shared->header+at;
 }else{
  j=(at-HEADER)/SLOT;skip=(at-HEADER)%SLOT;limit=SLOT-skip;
  if(j>=shared->published+150){ /* Demuxer probing the tail. */
   memset(reply,0,limit);src=reply;
  }else{
   while(j>=shared->published){
    if(shared->stop||waited++>=400)return EIO;
    delay_ms(5);
   }
   BARRIER();
   if(j+RING<shared->published)return EIO;
   src=shared->slots[j%RING]+skip;
   if(n>limit)n=limit;
   memcpy(reply,src,n);BARRIER();
   if(j+RING<shared->published)return EIO;
   src=reply;
   if(n==limit&&j+1>shared->consumed)shared->consumed=j+1;
  }
 }
 if(n>limit)n=limit;
 if(MsgReply(c->rcvid,n,src,n)==0&&kind==_IO_XTYPE_NONE)ocb->offset=off+n;
 return _RESMGR_NOREPLY;
}
static void *graph(void *unused){
 char path[128];
 const char *sink=shared->audio?(shared->low_delay?"mixer:DSPOUT_TDM1_20_SAD":"mixer:DSPOUT_TDM1_20_SAD?delay=130"):"mixer:DSPOUT_TDM2_20?delay=130";
 int fd,v,rc,id=-1,one=1;
 uint64_t track=1;struct iovec vec[2];unsigned char events[2048];
 (void)unused;
 snprintf(path,sizeof path,"/dev/io-media/graphs/trackplayer/r10_%ld",(long)getpid());
 fd=open(path,O_RDWR|O_CREAT|O_EXCL,0626);if(fd<0)die("graph_open",errno);
 v=1;rc=devctl(fd,0xc0040f00,&v,4,NULL);
 if(rc){unlink(path);die("create",rc);}
 v=1000;if((rc=devctl(fd,0x80040f0b,&v,4,NULL)))die("rate",rc);
 v=250;if((rc=devctl(fd,0x80040f0c,&v,4,NULL)))die("notify",rc);
 SETIOV(&vec[0],&one,4);SETIOV(&vec[1],sink,strlen(sink)+1);
 if((rc=devctlv(fd,0x80080f20,2,0,vec,NULL,&id)))die("output",rc);
 /* "file:" is the form proven on the car for sound */
 if(shared->audio)snprintf(path,sizeof path,"file:%s",url);else snprintf(path,sizeof path,"%s",url);
 SETIOV(&vec[0],&track,8);SETIOV(&vec[1],path,strlen(path)+1);
 if((rc=devctlv(fd,0x80040f01,2,0,vec,NULL,NULL)))die("input",rc);
 if((rc=devctl(fd,0xf06,NULL,0,NULL)))die("play",rc);
 fprintf(stderr,"oem_graph=playing output=%s\n",sink);
 while(!shared->stop&&getppid()>1){
  int i=0,n=_readx(fd,events,sizeof events,0x4000,NULL,0);
  if(n<0&&errno!=EAGAIN&&errno!=EINTR)die("events",errno);
  while(i+8<=n){
   unsigned len,type;memcpy(&len,events+i,4);memcpy(&type,events+i+4,4);
   if(len<8||len>(unsigned)(n-i))die("event_size",len);
   if(shared->audio&&shared->tone&&(type==1||type==5)){
    if(type==5){shared->position=1500;close(fd);_exit(0);}
   }else if(type==1||type==5||type==8){event_note(fd,events+i,len,type);die("event",type);}
   if(type==2&&len>=24){
    int64_t pos;memcpy(&pos,events+i+16,8);
    if(pos>0&&pos<=(shared->audio?12000000:(int64_t)COUNT*1000/shared->rate)){shared->position_at=(unsigned)player_clock();shared->position=(unsigned)pos;}
   }
   /* io-media pads every event to 8 bytes; Audi's own client steps the same way. */
   i+=(int)((len+7u)&~7u);
  }
  delay_ms(15);
 }
 /* The main thread still answers the media server's reads here. In the car (29 Dec) it did not: the
  * server waited for us, we for the server, and the receiver for this program - everything stood still. */
 close(fd);_exit(0);return NULL;
}
static void serve(struct player *p){
 static iofunc_attr_t attr;
 static resmgr_connect_funcs_t con;
 static resmgr_io_funcs_t io;
 dispatch_t *d;dispatch_context_t *c;resmgr_attr_t opts;pthread_t thread;
 int fd;
 shared=p;
 for(fd=0;fd<1024;fd++)if(fd!=2)close(fd);
 signal(SIGALRM,SIG_DFL);alarm(10);
 snprintf(url,sizeof url,"/dev/mmi-r10-%ld.%s",(long)getpid(),p->audio?"wav":"mp4");
 d=dispatch_create();if(!d)die("dispatch",errno);
 iofunc_func_init(_RESMGR_CONNECT_NFUNCS,&con,_RESMGR_IO_NFUNCS,&io);
 io.read=read_movie;
 iofunc_attr_init(&attr,S_IFREG|0444,NULL,NULL);attr.nbytes=p->audio?AUDIO_HEAD+p->ring.length:MOVIE_LENGTH;
 memset(&opts,0,sizeof opts);opts.nparts_max=1;opts.msg_max_size=2048;
 if(resmgr_attach(d,&opts,url,_FTYPE_ANY,0,&con,&io,&attr)<0)die("attach",errno);
 c=dispatch_context_alloc(d);if(!c)die("context",errno);
 if(pthread_create(&thread,NULL,graph,NULL))die("thread",errno);
 for(;;){
  c=dispatch_block(c);if(!c)die("dispatch_block",errno);
  dispatch_handler(c);if(!p->stop&&getppid()>1)alarm(10);
 }
}
static const char *image_path;
void player_set_path(const char *path){if(path&&path[0]=='/')image_path=path;}
#define WORKER_MAGIC 0x52323255u
int player_worker(int probe){
 struct stat st;struct player *p;
 if(fstat(0,&st)||st.st_size!=sizeof(*p))return 66;
 p=mmap(NULL,sizeof(*p),PROT_READ|PROT_WRITE,MAP_SHARED,0,0);
 if(p==MAP_FAILED)return 67;
 if(p->magic!=WORKER_MAGIC||p->owner!=getppid()||p->owner<=1||p->probe!=(unsigned)probe)return 68;
 p->ready=1;
 if(probe)return 0;
 serve(p);return 69;
}
/* helpers that were told to end and have not yet */
#define LEFT 8
static struct {struct player *p;uint64_t at;int step;} left[LEFT];
void player_reap(void){
 uint64_t now=player_clock();int i,st;
 for(i=0;i<LEFT;i++)if(left[i].p){
  pid_t r=getenv("MMI_SOUND_HANG")?0:waitpid(left[i].p->child,&st,WNOHANG);
  if(r>0||(r<0&&errno==ECHILD)){
   if(left[i].step)fprintf(stderr,"oem_worker_gone ms=%lu\n",(unsigned long)(now-left[i].at));
   munmap(left[i].p,sizeof(*left[i].p));left[i].p=NULL;continue;
  }
  if(!left[i].step&&now-left[i].at>1000){left[i].step=1;kill(left[i].p->child,SIGKILL);}
  if(left[i].step==1&&now-left[i].at>3000){left[i].step=2;fprintf(stderr,"oem_worker_stuck pid=%ld\n",(long)left[i].p->child);}
 }
}
/* how many do not end although killed: the MMI's media server holds them */
int player_stuck(void){int i,n=0;player_reap();for(i=0;i<LEFT;i++)n+=left[i].p&&left[i].step==2;return n;}
static struct player *launch(const unsigned char *cfg,size_t cn,const unsigned char *s,size_t n,unsigned hz,int tone){
 int fd=-1,map[3],probe=(!hz&&!cfg);char name[56],*args[3],*env[]={NULL};
 struct player *p=MAP_FAILED;pid_t child;
 if(!image_path)return NULL;
 snprintf(name,sizeof name,"/r22-media-%ld",(long)getpid());
 fd=shm_open(name,O_CREAT|O_EXCL|O_RDWR,0600);
 if(fd<0)goto failed;
 if(shm_unlink(name)||ftruncate(fd,sizeof(*p))||fcntl(fd,F_SETFD,0)<0)goto failed;
 p=mmap(NULL,sizeof(*p),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
 if(p==MAP_FAILED)goto failed;
 /* Newly sized shared memory is zero filled. Do not fault in unused slots. */
 p->magic=WORKER_MAGIC;p->owner=getpid();p->probe=probe;p->audio=hz;p->tone=tone;
 p->rate=movie_rate();p->low_delay=getenv("MMI_LOW_DELAY")&&!strcmp(getenv("MMI_LOW_DELAY"),"1");
 if(hz){if(audio_init(&p->ring,hz,tone))goto failed;}
 else if(!probe&&(movie_init(p->header,cfg,cn)||player_push(p,s,n)))goto failed;
 map[0]=fd;map[1]=2;map[2]=2;
 args[0]=(char*)image_path;args[1]=probe?"--media-probe":"--media-worker";args[2]=NULL;
 child=spawn(image_path,3,map,NULL,args,env);
 if(child<=0)goto failed;
 close(fd);p->child=child;return p;
failed:
 fprintf(stderr,"oem_launch_failed errno=%d\n",errno);
 if(fd>=0)close(fd);
 if(p!=MAP_FAILED)munmap(p,sizeof(*p));
 return NULL;
}
int player_probe(void){
 struct player *p=launch(NULL,0,NULL,0,0,0);int i,status,ok=0;
 if(!p)return -1;
 for(i=0;i<100;i++){
  pid_t r=waitpid(p->child,&status,WNOHANG);
  if(r==p->child){p->child=-1;ok=p->ready&&WIFEXITED(status)&&!WEXITSTATUS(status);break;}
  if(r<0&&errno!=EINTR){if(errno==ECHILD)p->child=-1;break;}
  delay_ms(10);
 }
 player_stop(p);return ok?0:-1;
}
struct player *player_audio_start(unsigned hz,int tone){
 return launch(NULL,0,NULL,0,hz,tone);
}
int player_audio_write(struct player *p,const void *data,size_t n){
 return audio_append(&p->ring,data,n);
}
unsigned player_audio_level(struct player *p){return p->ring.produced-p->ring.consumed;}
/* silence the player needs now, in bytes (air_hold.h) */
unsigned player_audio_quiet(struct player *p){
 unsigned now=(unsigned)player_clock(),want=p->want;
 return air_quiet(p->ring.produced,want,want?now-p->want_at:0,p->audio,p->position,now-p->position_at);
}
struct player *player_start(const unsigned char *cfg,size_t cn,const unsigned char *s,size_t n){
 return launch(cfg,cn,s,n,0,0);
}
int player_status(struct player *p,unsigned *ms,unsigned *slots){
 int st;pid_t r;
 *ms=p->position;*slots=p->audio?p->ring.consumed:p->consumed;
 if(p->child<=0)return -1;
 r=waitpid(p->child,&st,WNOHANG);
 if(r>0||(r<0&&errno==ECHILD)){
  fprintf(stderr,"oem_worker_exit=%d\n",r>0?st:-1);p->child=-1;return -1;
 }
 return 0;
}
void player_stop(struct player *p){
 int st,i;
 if(!p)return;
 p->stop=1;
 if(p->child>0){
  pid_t r=0;
  const char *hang=getenv("MMI_SOUND_HANG"); /* desk test: as if it never ends */
  if(!hang)for(i=0;i<3;i++){r=waitpid(p->child,&st,WNOHANG);if(r!=0)break;delay_ms(5);}
  if(!r||(r<0&&errno==EINTR)){
   /* Never wait here: the picture and the knob run in this same loop. player_reap() looks after it. */
   for(i=0;i<LEFT;i++)if(!left[i].p){left[i].p=p;left[i].at=player_clock();left[i].step=0;break;}
   if(i==LEFT)fprintf(stderr,"oem_worker_forgotten pid=%ld\n",(long)p->child);
   return;
  }
 }
 munmap(p,sizeof(*p));
}
