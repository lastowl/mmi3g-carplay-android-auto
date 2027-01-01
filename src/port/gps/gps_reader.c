/* SPDX-License-Identifier: GPL-3.0-or-later. See car_gps.h.
 * The file is asked four times a second, without waiting (O_NONBLOCK gives the present record). Should a call block all the same,
 * only this thread stands still: gps_latest never waits, and gps_close leaves a stuck thread behind instead of joining it. */
#include "car_gps.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifndef GPS_EVERY       /* ms; the tests use a faster clock */
#define GPS_EVERY 250
#define GPS_AGAIN 5000  /* after a failed open */
#define GPS_OLD 3000    /* no new record for so long: stale */
#define GPS_FROZEN 6000 /* new records, but the satellites' clock stands still: no reception */
#endif
struct gps_reader {
 pthread_t id;pthread_mutex_t lock;volatile int stop,done,left; /* stop, done and left under the lock */
 enum gps_state state;struct gps_fix fix;unsigned number;uint64_t at;
 char node[96];
};
static uint64_t ms(void){struct timespec t;return clock_gettime(CLOCK_MONOTONIC,&t)?0:(uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;}
static void nap(unsigned m){struct timespec t;t.tv_sec=(time_t)(m/1000);t.tv_nsec=(long)(m%1000)*1000000L;nanosleep(&t,NULL);}
static int stopped(struct gps_reader *r){int s;pthread_mutex_lock(&r->lock);s=r->stop;pthread_mutex_unlock(&r->lock);return s;}
static int pause_for(struct gps_reader *r,unsigned m){while(m){unsigned k=m>50?50:m;if(stopped(r))return 1;nap(k);m-=k;}return stopped(r);}
static void say(struct gps_reader *r,enum gps_state s){pthread_mutex_lock(&r->lock);r->state=s;pthread_mutex_unlock(&r->lock);}
static void wipe(struct gps_reader *r){pthread_mutex_destroy(&r->lock);memset(r,0,sizeof *r);free(r);}
static void *run(void *v){
 struct gps_reader *r=v;struct sched_param sp;int fd=-1,policy,leave,seen=0,odd=0;uint32_t stamp=0,clock=0;uint64_t ticked=0;unsigned wait=0;
 /* never in the way of the picture and the sound; but not below 10, where Audi's menus are: there it got no turn at all when they were busy */
 if(!pthread_getschedparam(pthread_self(),&policy,&sp)&&sp.sched_priority>10){sp.sched_priority--;pthread_setschedparam(pthread_self(),policy,&sp);}
 while(!pause_for(r,wait)){
  uint8_t b[GPS_RECORD+8];struct gps_fix f;ssize_t n;uint32_t c;uint64_t now;
  wait=GPS_EVERY;
  if(fd<0&&(fd=open(r->node,O_RDONLY|O_NONBLOCK))<0){say(r,GPS_NO_FILE);seen=0;wait=GPS_AGAIN;continue;}
  n=lseek(fd,0,SEEK_SET)?-1:read(fd,b,sizeof b);
  if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
  if(gps_parse(b,n<0?0:(size_t)n,&f)){
   if(seen&&++odd<4)continue; /* caught while it was being written: look again before giving up */
   odd=0;close(fd);fd=-1;say(r,GPS_WAITING);wait=GPS_AGAIN;continue;} /* gone or a kind we do not know */
  odd=0;
  if(seen&&f.stamp==stamp)continue;
  now=ms();c=f.hour*3600u+f.minute*60u+f.second;
  if(!seen||c!=clock){clock=c;ticked=now;}
  stamp=f.stamp;
  pthread_mutex_lock(&r->lock);
  /* the first record may be an old one of a service that has stopped: believe it when a second one follows */
  if(!seen){if(r->state==GPS_NO_FILE)r->state=GPS_WAITING;}
  else if(!f.good||now-ticked>=GPS_FROZEN)r->state=GPS_NO_FIX;
  else{r->state=GPS_OK;r->fix=f;r->number++;r->at=now;}
  pthread_mutex_unlock(&r->lock);
  seen=1;
 }
 if(fd>=0)close(fd);
 pthread_mutex_lock(&r->lock);r->done=1;leave=r->left;pthread_mutex_unlock(&r->lock);
 if(leave)wipe(r);
 return NULL;
}
struct gps_reader *gps_open(const char *node){
 struct gps_reader *r;
 if(!node)node=GPS_NODE;
 if(strlen(node)>=sizeof r->node||!(r=calloc(1,sizeof *r)))return NULL;
 strcpy(r->node,node);r->state=GPS_WAITING;
 if(pthread_mutex_init(&r->lock,NULL)){free(r);return NULL;}
 if(pthread_create(&r->id,NULL,run,r)){wipe(r);return NULL;}
 return r;
}
enum gps_state gps_latest(struct gps_reader *r,struct gps_fix *f,unsigned *number){
 enum gps_state s;
 if(!r)return GPS_NO_FILE;
 if(pthread_mutex_trylock(&r->lock))return GPS_WAITING; /* being written this moment: next time */
 s=r->state;
 if(s==GPS_OK&&ms()-r->at>=GPS_OLD)s=GPS_STALE;
 if(s==GPS_OK){if(f)*f=r->fix;if(number)*number=r->number;}
 pthread_mutex_unlock(&r->lock);
 return s;
}
const char *gps_state_name(enum gps_state s){static const char *const n[]={"no_file","waiting","no_fix","stale","ok"};return (unsigned)s<5?n[s]:"?";}
void gps_close(struct gps_reader *r){
 int i,done=0;pthread_t id;
 if(!r)return;
 id=r->id;
 pthread_mutex_lock(&r->lock);r->stop=1;pthread_mutex_unlock(&r->lock);
 for(i=0;i<50&&!done;i++){pthread_mutex_lock(&r->lock);done=r->done;if(!done&&i==49)r->left=1;pthread_mutex_unlock(&r->lock);if(!done&&i<49)nap(10);}
 if(done){pthread_join(id,NULL);wipe(r);}
 else pthread_detach(id); /* it frees itself if it ever comes back */
}
