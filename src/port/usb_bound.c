/* SPDX-License-Identifier: GPL-3.0-only */
#include "usb_bound.h"
struct job{int (*fn)(struct usbd_connection *);struct usbd_connection *c;pthread_mutex_t lock;int done,rc;};
static volatile int hung;
int usb_disconnect_hung(void){return hung;}
static unsigned long at_ms(void){struct timespec t;return clock_gettime(CLOCK_MONOTONIC,&t)?0:(unsigned long)t.tv_sec*1000ul+t.tv_nsec/1000000;}
static void *run(void *v){
 struct job *j=v;int rc=j->fn(j->c);
 pthread_mutex_lock(&j->lock);j->rc=rc;j->done=1;pthread_mutex_unlock(&j->lock);return NULL;
}
int usb_disconnect_bounded(int (*fn)(struct usbd_connection *),struct usbd_connection *c,const char *name){
 struct job *j=calloc(1,sizeof *j);struct timespec nap={0,5000000L};pthread_t t;
 unsigned long from=at_ms(),limit=hung?300:2000,ms;int done=0,rc=0;
 if(!j)return -2;
 j->fn=fn;j->c=c;pthread_mutex_init(&j->lock,NULL);
 if(pthread_create(&t,NULL,run,j)){pthread_mutex_destroy(&j->lock);free(j);printf("usb_disconnect=%s result=no_thread\n",name);return -2;}
 pthread_detach(t);
 do{
  pthread_mutex_lock(&j->lock);done=j->done;rc=j->rc;pthread_mutex_unlock(&j->lock);
  ms=at_ms()-from;if(!done)nanosleep(&nap,NULL);
 }while(!done&&ms<limit);
 if(!done){hung=1;printf("usb_disconnect=%s result=hung ms=%lu\n",name,ms);fflush(stdout);return -2;}
 pthread_mutex_destroy(&j->lock);free(j);
 if(rc||ms>=100)printf("usb_disconnect=%s result=%d ms=%lu\n",name,rc,ms);
 return rc;
}
