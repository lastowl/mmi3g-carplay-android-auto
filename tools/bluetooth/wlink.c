/* SPDX-License-Identifier: GPL-3.0-only
 * wlink DEVICE IDENTITY_DIR CRYPTO_LIB SETTINGS SECONDS
 * Wireless CarPlay start-up over an open Bluetooth channel: iAP2 link, identification, certificate,
 * Wi-Fi details, start. Message layout from LIVI and xcertplay (GPL-3.0); link, message and certificate
 * code are the ones the cable version uses. The password is never printed.
 * SETTINGS lines: name= btmac= ssid= pass= channel= ip= port= devid= key= version= ; without ssid= this is
 * a probe: it stops 3 s after the phone asked for the Wi-Fi details and never answers that.
 * Exit: 0 done, 2 no answer, 3 link lost, 4 identification refused, 5 certificate refused, 6 time ran out later, 7 channel closed. */
#include "cp_identity.h"
#include "cp_auth.h"
#include "protocol/iap2_link.h"
#include "protocol/iap2_csm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <termios.h>
#include <time.h>
#include <dlfcn.h>
#define SLOT 17408u
#define SLOTS 6u
static struct { char name[64],ssid[33],pass[64],ip[64],devid[18],key[65],version[32];unsigned char mac[6];int channel,port; } cf;
static unsigned char slot[SLOTS][SLOT],store[MMI_CSM_MAX_FRAME],out[131072];
static size_t slot_n[SLOTS],used;static unsigned head,count;
static struct cp_auth *auth;static uint64_t now,began;
static int bad,identified,accepted,auth_on,verified,wifi_sent,starts,available,closed,wanted;static uint64_t last_start;
static uint64_t clock_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000u+(uint64_t)(t.tv_nsec/1000000);}
static void say(const char *s){printf("t=%lu %s\n",(unsigned long)(now-began),s);fflush(stdout);}
static int fail(int code,const char *why){if(!bad){bad=code;say(why);}return -1;}
static int queue(void *v,const unsigned char *p,size_t n){unsigned i=(head+count)%SLOTS;(void)v;
 if(!n||n>SLOT||count==SLOTS)return fail(3,"queue_full");memcpy(slot[i],p,n);slot_n[i]=n;++count;return 0;}
static int par(unsigned char *b,size_t cap,size_t *n,unsigned id,const void *p,size_t len){size_t k=mmi_csm_param_encode(b+*n,cap-*n,(uint16_t)id,p,len);if(!k)return -1;*n+=k;return 0;}
static int str(unsigned char *b,size_t cap,size_t *n,unsigned id,const char *s){return par(b,cap,n,id,s,strlen(s)+1);}
static int u8(unsigned char *b,size_t cap,size_t *n,unsigned id,int v){unsigned char c=(unsigned char)v;return par(b,cap,n,id,&c,1);}
static int frame(unsigned id,const unsigned char *b,size_t n){static unsigned char f[4096];size_t k=mmi_csm_encode(f,sizeof f,(uint16_t)id,b,n);return k?queue(NULL,f,k):fail(3,"encode");}
#define B b,sizeof b,&n
#define G g,sizeof g,&k
static int identification(void){
 static const unsigned char sent[]={0xaa,1,0xaa,3,0x57,3,0x43,1},got[]={0xaa,0,0xaa,2,0xaa,4,0xaa,5,0x43,0,0x4e,0x0d,0x4e,0x0e,0x57,2},zero[2]={0,0},one[2]={0,1},ma[2]={0,20};
 unsigned char b[1024],g[256];size_t n=0,k=0;int e;
 e=str(B,0,cf.name)||str(B,1,"Native Receiver")||str(B,2,"Local Development")||str(B,3,"K0942-DEVELOPMENT")||str(B,4,"1.1")||str(B,5,"SH7785")
  ||par(B,6,sent,sizeof sent)||par(B,7,got,sizeof got)||u8(B,8,0)||par(B,9,ma,2)||str(B,12,"en")||str(B,13,"en")
  ||par(G,0,zero,2)||str(G,1,"blue")||par(G,2,NULL,0)||par(G,3,cf.mac,6)||par(B,17,g,k);
 k=0;e=e||par(G,0,one,2)||str(G,1,cf.ssid[0]?cf.ssid:cf.name)||par(G,2,NULL,0)||par(G,4,NULL,0)||par(B,24,g,k);
 return e?fail(3,"encode"):frame(0x1d01,b,n);}
static int wifi(void){unsigned char b[256];size_t n=0;
 return str(B,1,cf.ssid)||str(B,2,cf.pass)||u8(B,3,2)||u8(B,4,cf.channel)?fail(3,"encode"):frame(0x5703,b,n);}
static int start(void){unsigned char b[1024],g[256],p[4]={0,0,0,0};size_t n=0,k=0;
 p[2]=(unsigned char)(cf.port>>8);p[3]=(unsigned char)cf.port;
 return str(G,0,cf.ssid)||str(G,1,cf.pass)||u8(G,2,cf.channel)||str(G,3,cf.ip)||par(B,1,g,k)||par(B,2,p,4)||str(B,3,cf.devid)||str(B,4,cf.key)||str(B,5,cf.version)?fail(3,"encode"):frame(0x4301,b,n);}
/* the wireless half of an availability message: 1 yes, 0 no, -1 not mentioned or damaged */
static int offered(const unsigned char *p,size_t n){size_t o=0,k,z,l;uint16_t id;const unsigned char *v,*w;int r=-1;
 while(mmi_csm_param_next(p,n,&o,&id,&v,&k)>0)if(id==1){z=0;while(mmi_csm_param_next(v,k,&z,&id,&w,&l)>0)if(id==0&&l==1)r=w[0]==1;}
 return r;}
static void message(void *v,uint16_t id,const unsigned char *p,size_t n){char t[80];int r;(void)v;
 if(bad)return;
 snprintf(t,sizeof t,"rx=%04x bytes=%u",id,(unsigned)n);say(t);
 if(id==0x1d00){if(!identified++)identification();else fail(4,"asked_to_identify_twice");return;}
 if(id==0x1d03){size_t o=0,k;uint16_t q;const unsigned char *w;while(mmi_csm_param_next(p,n,&o,&q,&w,&k)>0){snprintf(t,sizeof t,"refused_field=%u",q);say(t);}fail(4,"identification=refused");return;}
 if(id==0x1d02){accepted=1;say("identification=accepted");}
 if(id==0x1d02||(id>=0xaa00&&id<=0xaa05)){
  if(!auth_on){if(cp_auth_start(auth,now,30000)){fail(5,"certificate=not_readable");return;}auth_on=1;}
  if(id==0x1d02)return;
  if((r=cp_auth_message(auth,id,p,n,now))!=0){snprintf(t,sizeof t,"certificate=%s code=%d",r==CP_AUTH_REJECTED?"refused":"failed",r);fail(5,t);return;}
  if(cp_auth_state(auth)==CP_AUTH_SUCCEEDED&&!verified){verified=1;say("certificate=accepted");}
  return;}
 if(!accepted||!verified){say("early_message=ignored");return;}
 if(id==0x5702)wanted=1;
 if(id==0x5702||id==0x4e0e){
  if(!cf.ssid[0]){say(id==0x5702?"wifi_request=seen_not_answered":"phone_named_itself");return;}
  if(wifi_sent<7&&!wifi()){++wifi_sent;say("wifi_details=sent");}
 }else if(id==0x4e0d)say(n==5&&p[4]==1?"phone_wireless_carplay=on":"phone_wireless_carplay=off");
 else if(id==0x4300){r=offered(p,n);available=r==1;snprintf(t,sizeof t,"wireless_offered=%s",r==1?"yes":r?"not_mentioned":"no");say(t);
  if(available&&cf.ssid[0]&&(!starts||now-last_start>=3000)&&!start()){++starts;last_start=now;say("start=sent");}}
}
static mmi_csm_parser parser;
static int deliver(void *v,uint8_t s,const unsigned char *p,size_t n){(void)v;return s!=10||mmi_csm_feed(&parser,p,n,message,NULL)||bad?-1:0;}
static int output(void *v,const unsigned char *p,size_t n){(void)v;if(n>sizeof out-used)return -1;memcpy(out+used,p,n);used+=n;return 0;}
static int hexs(const char *s,int n){int i;for(i=0;i<n;i++)if(!strchr("0123456789abcdefABCDEF",s[i])||!s[i])return 0;return !s[n];}
static int settings(const char *file){FILE *f=fopen(file,"r");char l[256];int m=0;if(!f)return -1;
 strcpy(cf.name,"MMI3G Development");strcpy(cf.version,"950.7.1");
#define SET(k,f) else if(!strcmp(l,k)){if(strlen(e)>=sizeof cf.f){fclose(f_);return -1;}strcpy(cf.f,e);}
 {FILE *f_=f;while(fgets(l,sizeof l,f)){char *e;l[strcspn(l,"\r\n")]=0;e=strchr(l,'=');if(!e||l[0]=='#')continue;*e++=0;
  if(!strcmp(l,"channel"))cf.channel=atoi(e);else if(!strcmp(l,"port"))cf.port=atoi(e);
  else if(!strcmp(l,"btmac")){unsigned x[6];int i;m=sscanf(e,"%2x:%2x:%2x:%2x:%2x:%2x",x,x+1,x+2,x+3,x+4,x+5)==6;for(i=0;m&&i<6;i++)cf.mac[i]=(unsigned char)x[i];}
  SET("name",name) SET("ssid",ssid) SET("pass",pass) SET("ip",ip) SET("devid",devid) SET("key",key) SET("version",version)}}
 fclose(f);if(!m||!cf.name[0])return -1;
 if(!cf.ssid[0])return 0;
 return strlen(cf.pass)<8||cf.channel<1||cf.channel>14||!cf.ip[0]||cf.port<1||cf.port>65535||strlen(cf.devid)!=17||!hexs(cf.key,64)||!cf.version[0]?-1:0;}
int main(int c,char **v){
 struct cp_soft_identity *id;struct cp_identity_provider pr;struct iap2_link *link;struct termios t;char err[192]="";unsigned char rx[4096];
 int fd,n,r,normal=0;uint64_t end,zero=0,done=0,stuck=0;
 if(c<6)return 64;
 setvbuf(stdout,NULL,_IOLBF,0);now=began=clock_ms();
 /* keep the crypto library loaded: it registers exit work, and unloading it first crashes at exit */
 if(!dlopen(v[3],RTLD_NOW|RTLD_LOCAL)){printf("crypto=%s\n",dlerror());return 65;}
 if(settings(v[4])){puts("settings=wrong");return 65;}
 id=cp_identity_open(v[2],v[3],err,sizeof err);if(!id){printf("identity=%s\n",err);return 65;}
 pr=cp_identity_provider(id);auth=cp_auth_create(&pr,queue,NULL);
 fd=open(v[1],O_RDWR|O_NONBLOCK|O_NOCTTY);if(fd<0){printf("open=%s\n",strerror(errno));return 66;}
 if(!tcgetattr(fd,&t)){t.c_iflag=t.c_oflag=t.c_lflag=0;t.c_cc[VMIN]=1;t.c_cc[VTIME]=0;tcsetattr(fd,TCSANOW,&t);}
 link=iap2_link_create(NULL,output,deliver);
 if(!auth||!link||mmi_csm_init(&parser,store,sizeof store))return 70;
 now=clock_ms();end=now+(uint64_t)atoi(v[5])*1000u;say(cf.ssid[0]?"mode=full":"mode=probe");
 iap2_link_start(link,0,now);
 while(!bad&&!closed&&now<end&&!(done&&now-done>=3000)){
  now=clock_ms();
  if(iap2_link_tick(link,now)||(auth_on&&!verified&&cp_auth_tick(auth,now))){fail(auth_on&&!verified?5:3,iap2_link_error(link)?iap2_link_error(link):"certificate=no_answer");break;}
  if(iap2_link_state(link)==IAP2_NORMAL){
   if(!normal){normal=1;say("link=up");}
   if(count){r=iap2_link_send(link,10,slot[head],slot_n[head],now);if(r<0){fail(3,"link_send");break;}
    if(!r){memset(slot[head],0,slot_n[head]);head=(head+1)%SLOTS;--count;}}
  }
  if(used){n=(int)write(fd,out,used>1024?1024:used);
   if(n>0){used-=(size_t)n;memmove(out,out+n,used);stuck=0;}
   else if(n<0&&errno!=EAGAIN&&errno!=EINTR){printf("write=%s\n",strerror(errno));closed=1;break;}
   else if(!stuck)stuck=now;else if(now-stuck>10000){fail(3,"write_blocked");break;}}
  n=(int)read(fd,rx,sizeof rx);
  if(n>0){zero=0;if(iap2_link_feed(link,rx,(size_t)n,now)){fail(3,iap2_link_error(link)?iap2_link_error(link):"feed");break;}}
  else{if(n<0&&errno!=EAGAIN&&errno!=EINTR){printf("read=%s\n",strerror(errno));closed=1;break;}
   if(!n){if(!zero){zero=now;}else if(now-zero>15000){say("read=nothing_for_15s");closed=1;break;}}
   if(!used||n<0)usleep(5000);}
  /* finished once the last thing asked of us has reached the phone */
  if(!done&&!count&&!used&&iap2_link_last_data_acked(link)&&(cf.ssid[0]?starts>0:verified&&wanted))done=now;
 }
 now=clock_ms();
 printf("summary link=%d identification=%d certificate=%d wifi_details=%d offered=%d starts=%d finished=%d code=%d closed=%d wifi_asked=%d\n",normal,accepted,verified,wifi_sent,available,starts,done!=0,bad,closed,wanted);
 iap2_link_destroy(link);cp_auth_destroy(auth);cp_identity_close(id);close(fd);memset(&cf,0,sizeof cf);
 fflush(stdout);_exit(done&&!bad?0:bad?bad:closed?7:!normal?2:6);} /* not return: OpenSSL is unloaded, its clean-up at exit would crash */
