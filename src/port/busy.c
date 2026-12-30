/* SPDX-License-Identifier: GPL-3.0-only
 * --busy PID: how much processor a program uses, from the thread times in /proc/PID/as
 * (DCMD_PROC_TIDSTATUS). Three looks two seconds apart. Exit 3 when it used more than 40 %
 * in every one of them: it runs in a loop. 0: it does not. 1: cannot tell. */
#include <devctl.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static uint64_t mono(void){struct timespec t;return clock_gettime(CLOCK_MONOTONIC,&t)?0:(uint64_t)t.tv_sec*1000000000u+t.tv_nsec;}
static int used(int fd,uint64_t *sum){
 union{uint64_t align;unsigned char b[224];}s;int32_t tid=1;int n=0;
 for(*sum=0;n<64;n++){
  uint64_t v;int32_t got;
  memset(&s,0,sizeof s);memcpy(s.b+4,&tid,4);
  if(devctl(fd,(int)0xc0e00807u,&s,sizeof s,NULL))break;
  memcpy(&got,s.b+4,4);if(got<tid)break;
  memcpy(&v,s.b+168,8);*sum+=v;tid=got+1;
 }
 return n?0:-1;
}
int mmi_busy(int pid){
 char p[40];int fd,i,high=0;uint64_t a,b,t,u;
 sprintf(p,"/proc/%d/as",pid);fd=open(p,O_RDONLY);if(fd<0){printf("busy=unknown pid=%d\n",pid);return 1;}
 if(used(fd,&a)){close(fd);printf("busy=unknown pid=%d\n",pid);return 1;}
 t=mono();printf("busy pid=%d percent=",pid);
 for(i=0;i<3;i++){
  struct timespec nap={2,0};unsigned pct;
  nanosleep(&nap,NULL);
  if(used(fd,&b)||(u=mono())<=t){close(fd);puts("unknown");return 1;}
  pct=b>a?(unsigned)((b-a)*100/(u-t)):0;printf("%s%u",i?",":"",pct);
  if(pct>40)high++;
  a=b;t=u;
 }
 puts("");close(fd);return high==3?3:0;
}
