/* SPDX-License-Identifier: GPL-3.0-only
 * Audi's object that handles the volume answers starts with the address of its function table, 0x088ce168. Word 12 of it
 * points to the state it handles (re-knob/v2.txt: the function at 0x08328488): there 0x7c is the level.
 * Only ordinary private memory of that program is read: nothing mapped from a device, shared or uncached. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/mman.h>
#include "volume.h"
#include "quiet.h"
#define TABLE 0x088ce168u
#define KIND 0x78
#define LEVEL 0x7c
#define STATE 0xc8
static volatile uint32_t where;static int memory=-1;
static int get(uint32_t at,void *b,size_t n){return lseek(memory,(off_t)at,SEEK_SET)==(off_t)-1||read(memory,b,n)!=(ssize_t)n?-1:0;}
#ifdef __QNX__
#include <devctl.h>
#include <sys/procfs.h>
static void look(int say){
 static procfs_mapinfo m[768];static uint32_t b[4096];int n=0,i,rc,found=0;unsigned long total=0;struct timespec t0,t1;
 int pid=mmi_menus_pid();char p[40];
 if(pid<=0)return;
 sprintf(p,"/proc/%d/as",pid);if(memory<0)memory=open(p,O_RDONLY);
 if(memory<0){fprintf(stderr,"volume=no_memory errno=%d\n",errno);return;}
 rc=devctl(memory,DCMD_PROC_MAPINFO,m,sizeof m,&n);if(rc){fprintf(stderr,"volume=no_list rc=%d\n",rc);return;}
 clock_gettime(CLOCK_MONOTONIC,&t0);if(n>768)n=768;
 for(i=0;i<n;i++){
  uint32_t at=(uint32_t)m[i].vaddr,end=at+(uint32_t)m[i].size,f=m[i].flags;
  if(say)fprintf(stderr,"volume_map vaddr=%08x size=%x flags=%08x\n",(unsigned)at,(unsigned)m[i].size,(unsigned)f);
  if(!(f&PROT_WRITE)||(f&(MAP_PHYS|MAP_STACK|PROT_NOCACHE))||(f&MAP_TYPE)==MAP_SHARED||m[i].size>0x4000000)continue;
  for(;at<end;at+=sizeof b){
   struct timespec nap={0,1000000L};size_t k,want=end-at<sizeof b?end-at:sizeof b;
   if(get(at,b,want))continue;
   total+=want;
   for(k=0;k<want/4;k++)if(b[k]==TABLE){
    uint32_t o=0,s=0,kind=0;unsigned char v=0;
    if(get(at+4*k+48,&o,4)||o<0x1000||(o&3)||get(o+STATE,&s,4)||get(o+KIND,&kind,4)||get(o+LEVEL,&v,1))continue;
    fprintf(stderr,"volume=found object=%08x state_at=%08x state=%u kind=%08x level=%u\n",(unsigned)(at+4*k),(unsigned)o,(unsigned)s,(unsigned)kind,v);
    if(!found++)where=o;
   }
   nanosleep(&nap,NULL);
  }
 }
 clock_gettime(CLOCK_MONOTONIC,&t1);
 fprintf(stderr,"volume_search found=%d kb=%lu ms=%ld\n",found,total/1024,(long)(t1.tv_sec-t0.tv_sec)*1000+(t1.tv_nsec-t0.tv_nsec)/1000000);
}
#else
static void look(int say){(void)say;(void)get;(void)memory;}
#endif
static void *search(void *v){(void)v;look(0);return NULL;}
void mmi_volume_begin(void){
 static int begun;pthread_t t;pthread_attr_t a;
 if(begun)return;
 begun=1;pthread_attr_init(&a);pthread_attr_setdetachstate(&a,PTHREAD_CREATE_DETACHED);
 if(pthread_create(&t,&a,search,NULL))fprintf(stderr,"volume=no_thread\n");
 pthread_attr_destroy(&a);
}
int mmi_volume_level(void){unsigned char v;uint32_t o=where;return !o||get(o+LEVEL,&v,1)?-1:v;}
int mmi_volume_watch(int seconds){
 unsigned char was[0x100],b[0x100];int i,k,known=0;
 look(1);
 for(i=0;i<seconds*20;i++){
  struct timespec nap={0,50000000L};uint32_t o=where;
  if(o&&!get(o,b,sizeof b)){
   if(!known||memcmp(b,was,sizeof b)){
    fprintf(stderr,"volume_change at_ms=%d level=%u",i*50,b[LEVEL]);
    for(k=0;k<256;k+=4)if(!known||memcmp(b+k,was+k,4)){uint32_t x;memcpy(&x,b+k,4);fprintf(stderr," %02x:%x",k,(unsigned)x);}
    fputc('\n',stderr);memcpy(was,b,sizeof b);known=1;
   }
  }
  nanosleep(&nap,NULL);
 }
 return where?0:1;
}
