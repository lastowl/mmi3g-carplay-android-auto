/* SPDX-License-Identifier: GPL-3.0-or-later. See android_net.h */
#include "android_net.h"
#include "adb_link.h"
#include "adb_key.h"
#include "online_mark.h"
#include "aa_usb.h"
#include "earth_answers.h"
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <signal.h>
#include <unistd.h>
#define SERVER "kh.google.com"
#define HERE "127.0.0.1" /* how the changed map program names us */
static struct {struct aa_usb *usb;pthread_t t;int tried,runs;volatile int stop;} me;
static uint64_t ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;}
static int on(const char *n){const char *e=getenv(n);return e&&!strcmp(e,"1");}
static void feed(void *a,const uint8_t *b,size_t n){adb_usb_in(a,b,n);}
static void *run(void *v){
 static const char *const hosts[]={SERVER,HERE,"github.com","release-assets.githubusercontent.com","objects.githubusercontent.com",NULL},*const names[]={"off","asking","waits_for_owner","online","broken"};
 struct adb_key *k=NULL;struct adb *a=NULL;struct earth *e=NULL;struct proxy *p=NULL;struct adb_config c;struct earth_config ec;struct proxy_ops o;struct proxy_limits l;struct proxy_numbers n;
 const char *f=getenv("MMI_ADB_KEY"),*x,*why="key";uint64_t began=ms(),now,told=0;int s,last=-1,r;(void)v;
 x=getenv("MMI_ADB_KEY_MAKER"); /* a process of its own is making it: a second one here would only take its time, and be lost with this session */
 if(f&&x&&atoi(x)>1&&access(f,R_OK)&&!kill((pid_t)atoi(x),0)){puts("android_internet=waits_for_key");fflush(stdout);while(!me.stop&&access(f,R_OK)&&!kill((pid_t)atoi(x),0))usleep(500000);}
 if(me.stop){why="stopped";goto done;}
 if(!f||!(k=adb_key_load(f,&me.stop)))goto done;
 {struct sched_param sp;int q;pthread_getschedparam(pthread_self(),&q,&sp);printf("android_internet=key_ready ms=%lu priority=%d\n",(unsigned long)(ms()-began),(int)sp.sched_priority);fflush(stdout);}
 r=aa_usb_debug_open(me.usb);if(r){why=r==-2?"debugging_is_off":"pipes";goto done;}
 memset(&c,0,sizeof c);c.ctx=me.usb;c.usb_out=aa_usb_debug_send;c.public_key=adb_key_public(k);
 why="memory";c.sign_ctx=k;c.sign=adb_key_sign;if(!(a=adb_open(&c)))goto done;
 memset(&ec,0,sizeof ec);adb_ops(a,&ec.net);ec.own=PROXY_CONNECTIONS;ec.server=SERVER;ec.name=HERE;ec.auth1=getenv("MMI_EARTH_AUTH1");ec.auth2=getenv("MMI_EARTH_AUTH2");
 if(!(e=earth_open(&ec)))goto done;
 memset(&l,0,sizeof l);l.hosts=hosts;x=getenv("MMI_INTERNET_RATE");l.rate=x?(uint32_t)atoi(x):100000;x=getenv("MMI_INTERNET_BUDGET");l.budget=x?(uint64_t)atoi(x):100000000u;
 earth_ops(e,&o);x=getenv("MMI_INTERNET_PORT");why="port";if(!(p=proxy_open(x?(unsigned)atoi(x):80,&o,&l)))goto done;
 why="stopped";
 while(!me.stop){struct timespec t={0,5000000L};int moved=0;
  for(r=0;adb_room(a)&&(r=aa_usb_debug_read(me.usb,feed,a))>0;)moved=1;
  if(r<0){why="cable";break;}
  adb_step(a);s=adb_state(a);now=ms();
  if(s!=last){last=s;printf("android_internet=%s\n",names[s]);fflush(stdout);proxy_link(p,s==ADB_ONLINE);}
  online_mark(s==ADB_ONLINE,now);
  if(s==ADB_BROKEN){why="broken";break;}
  earth_step(e,now,s==ADB_ONLINE);
  for(r=0;r<4&&proxy_step(p,now);r++)moved=1;
  if(now-told>10000){told=now;proxy_count(p,&n);printf("android_internet_state=%s bytes=%lu opened=%u refused=%u failed=%u\n",names[s],(unsigned long)n.bytes,n.opened,n.refused,n.failed);}
  if(!moved)nanosleep(&t,NULL);else{t.tv_nsec=1000000L;nanosleep(&t,NULL);}
 }
done:
 printf("android_internet=ended why=%s\n",why);
 online_mark(0,0);
 if(p){proxy_link(p,0);proxy_close(p);}
 if(e)earth_close(e);
 adb_close(a);adb_key_free(k);return NULL;
}
void android_net_start(struct aa_usb *u){
 pthread_attr_t at;struct sched_param sp;
 if(me.tried||!on("MMI_INTERNET")||!on("MMI_ANDROID_DEBUG"))return;
 me.tried=1;me.usb=u;me.stop=0;/* The program runs at 40; at that priority the making of a key kept the USB service itself from running and ended Android Auto (adbaa3) */
 pthread_attr_init(&at);pthread_attr_getschedparam(&at,&sp);sp.sched_priority=10;
 pthread_attr_setinheritsched(&at,PTHREAD_EXPLICIT_SCHED);pthread_attr_setschedpolicy(&at,SCHED_RR);pthread_attr_setschedparam(&at,&sp);
 if(!pthread_create(&me.t,&at,run,NULL))me.runs=1;else puts("android_internet=no_thread");
 pthread_attr_destroy(&at);
}
void android_net_stop(void){if(me.runs){me.stop=1;pthread_join(me.t,NULL);me.runs=0;}me.tried=0;}
