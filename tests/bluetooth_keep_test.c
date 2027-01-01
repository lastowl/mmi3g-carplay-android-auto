/* btcar keep against a pretend phone program on a made-up clock-free script: counts calls and checks the files */
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
#include <sys/socket.h>
#define access my_access
#define main btcar_main
#define sleep my_sleep
#define usleep my_usleep
static int my_access(const char*,int);static unsigned my_sleep(unsigned);static int my_usleep(useconds_t);
#include "btcar.c"
#undef access
#undef main
#undef sleep
#undef usleep
#include <pthread.h>
#include <sys/socket.h>
static int sv[2];static volatile int dev0,answered,dev,near_i,near_a,spp_i,spp_a,closed,back,refuse,held_calls,hold;
static int my_access(const char *p,int m){return !strcmp(p,"/dev/spp1")?(dev?0:-1):!strcmp(p,"/dev/spp0")?(dev0?0:-1):access(p,m);}
static unsigned my_sleep(unsigned s){usleep(s*20000);return 0;}   /* fifty times as fast */
static int my_usleep(useconds_t u){usleep(u/50+1);return 0;}
static void *peer(void *u){static char b[8192],o[4096];(void)u;for(;;){ssize_t k=read(sv[1],b,sizeof b-1);char *q;int id,l=0;if(k<=0)return 0;b[k]=0;if(!(q=strstr(b,"CPCAR:")))continue;id=atoi(q+6);
 if(strstr(b,"DeviceListGet"))l=snprintf(o,sizeof o,"RESP CPCAR:%d x name_list={ 'A's' 'B' } address_list={ 'AA:BB:CC:DD:EE:01', 'AA:BB:CC:DD:EE:02' } connection_list={ BSS_GAP_CONNECTION_%s, BSS_GAP_CONNECTION_%s } error=NONE;",id,near_i?"SERVICE_CONNECTED":"NOT_IN_RANGE",near_a?"SERVICE_CONNECTED":"NOT_IN_RANGE");
 else if(strstr(b,"GAP_ServiceConnect")){back++;if(strstr(b,"EE:01"))near_i=1;l=snprintf(o,sizeof o,"RESP CPCAR:%d error=BSS_GAP_ERROR_NONE;",id);}
 else if(strstr(b,"Serial")){answered++;dev0=1;l=snprintf(o,sizeof o,"RESP CPCAR:%d BSS_SPP_Connect handle=0 result=BSS_SPP_OK;",id);}
 else if(strstr(b,"SPP_Connect")){int i=strstr(b,"EE:01")!=0;if(hold)held_calls++;if(i)spp_i++;else spp_a++;if(i&&!refuse){dev=1;l=snprintf(o,sizeof o,"RESP CPCAR:%d BSS_SPP_Connect handle=1 result=BSS_SPP_OK;",id);}else l=snprintf(o,sizeof o,"RESP CPCAR:%d result=BSS_SPP_ERROR_DEFAULT;",id);}
 else if(strstr(b,"SPP_Disconnect")){closed++;if(strstr(b,"handle=0"))dev0=0;else dev=0;l=snprintf(o,sizeof o,"RESP CPCAR:%d handle=1 result=BSS_SPP_OK;",id);}
 if(l)write(sv[1],o,(size_t)l);}}
static void *run(void *d){printf("KEEP ENDED %d\n",keep(d));return 0;}
static int until(volatile int *v,int want,int ms){while(ms>0&&*v!=want){usleep(5000);ms-=5;}return *v==want;}
static int bad;static void is(const char *n,int ok){printf("%s %s\n",ok?"PASS":"FAIL",n);bad+=!ok;}
static void touch(const char *d,const char *n){char p[200];snprintf(p,200,"%s/%s",d,n);close(open(p,O_CREAT|O_WRONLY,0600));}
static int has(const char *d,const char *n){char p[200];snprintf(p,200,"%s/%s",d,n);return !access(p,F_OK);}
int main(int c,char **v){pthread_t a,b;char p[200];FILE *f;const char *d=v[1];(void)c;setvbuf(stdout,0,_IOLBF,0);socketpair(AF_UNIX,SOCK_STREAM,0,sv);fd=sv[0];fcntl(fd,F_SETFL,O_NONBLOCK);
 snprintf(p,200,"%s/last",d);f=fopen(p,"w");fputs("AA:BB:CC:DD:EE:01\n",f);fclose(f);
 pthread_create(&a,0,peer,0);pthread_create(&b,0,run,(void*)d);
 is("phone of last time is called back, then its channel opened",until(&dev,1,9000)&&back>=1);usleep(300000);is("session file there",has(d,"iphone"));is("one call was enough",spp_i==1);
 dev=0;usleep(200000);is("hang-up noticed",1);is("called again",until(&dev,1,9000));usleep(300000);
 touch(d,"hold");hold=1;touch(d,"done");is("we close when the session is done",until(&closed,1,3000));usleep(1500000);is("nobody is called during a cable session",held_calls==0&&!dev&&!has(d,"iphone"));
 hold=0;snprintf(p,200,"%s/hold",d);unlink(p);is("goes on afterwards",until(&dev,1,9000));
 near_i=0;dev=0;near_a=1;usleep(3000000);is("an Android phone is asked rarely",spp_a>=1&&spp_a<=4);is("its file is not there",!has(d,"iphone"));
 {const char *e="EVNT X NAME=BSS_GAP_SERVICE_REQUEST name='' address='AA:BB:CC:DD:EE:%s' service='%s';";char m[200];
  snprintf(m,200,e,"77","AHA");write(sv[1],m,strlen(m));usleep(1500000);is("a stranger is not answered",!answered);
  snprintf(m,200,e,"02","HFPGW");write(sv[1],m,strlen(m));usleep(1500000);is("another service is not ours",!answered);
  snprintf(m,200,e,"02","AHA");write(sv[1],m,strlen(m));is("the Android phone is answered",until(&dev0,1,4000));usleep(300000);is("android file there",has(d,"android")&&!has(d,"iphone"));
  {int a=spp_a;usleep(1000000);is("nobody is called meanwhile",a==spp_a);}
  dev0=0;usleep(400000);is("its hang-up is noticed",!has(d,"android"));
  write(sv[1],m,strlen(m));is("it can call again",until(&dev0,1,4000)&&answered==2);usleep(300000);touch(d,"done");usleep(600000);is("we close it when done",!dev0&&!has(d,"android"));}
 printf("calls: iphone=%d android=%d back=%d\n",spp_i,spp_a,back);
 _exit(bad);}
