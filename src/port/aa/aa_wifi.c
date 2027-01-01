/* SPDX-License-Identifier: GPL-3.0-or-later. See aa_wifi.h. */
#include "aa_wifi.h"
#include <stdio.h>
#include <string.h>
enum {START=1,ASK_INFO,INFO,VERSION,VERSION_SAID,JOINED,START_SAID,PING,PONG};
static size_t num(uint8_t *o,uint64_t v){size_t n=0;do{o[n]=(uint8_t)(v&127);v>>=7;if(v)o[n]|=128;n++;}while(v);return n;}
static size_t text(uint8_t *o,int field,const char *s){size_t z=strlen(s),n=0;o[n++]=(uint8_t)(field<<3|2);n+=num(o+n,z);memcpy(o+n,s,z);return n+z;}
static size_t value(uint8_t *o,int field,uint64_t v){o[0]=(uint8_t)(field<<3);return 1+num(o+1,v);}
static int out(struct aa_wifi *w,int id,const uint8_t *b,size_t n){uint8_t f[1028];int rc;if(n>1024)return -1;f[0]=(uint8_t)(n>>8);f[1]=(uint8_t)n;f[2]=0;f[3]=(uint8_t)id;memcpy(f+4,b,n);rc=w->write(w->ctx,f,n+4);memset(f,0,sizeof f);return rc?-1:0;}
/* a number field; missing: other. -1 in *bad when the bytes are no message */
static int64_t find(const uint8_t *b,size_t n,unsigned field,int64_t other,int *bad){
 size_t i=0;*bad=0;
 while(i<n){uint64_t t=0,v=0;int s;
  for(s=0;;s+=7){if(i>=n||s>63)goto no;t|=(uint64_t)(b[i]&127)<<s;if(!(b[i++]&128))break;}
  if((t&7)==0){for(s=0;;s+=7){if(i>=n||s>63)goto no;v|=(uint64_t)(b[i]&127)<<s;if(!(b[i++]&128))break;}if(t>>3==field)other=(int64_t)v;}
  else if((t&7)==2){for(s=0;;s+=7){if(i>=n||s>63)goto no;v|=(uint64_t)(b[i]&127)<<s;if(!(b[i++]&128))break;}if(v>n-i)goto no;i+=(size_t)v;}
  else if((t&7)==1){if(n-i<8)goto no;i+=8;}else if((t&7)==5){if(n-i<4)goto no;i+=4;}else goto no;}
 return other;
no:*bad=1;return other;}
int aa_wifi_begin(struct aa_wifi *w,const struct aa_wifi_net *net,int (*write)(void *,const uint8_t *,size_t),void *ctx){
 uint8_t b[24];size_t n;memset(w,0,sizeof *w);
 if(!net||!net->ip||!net->name||!net->password||!net->bssid||!*net->name||strlen(net->name)>32||strlen(net->password)>64||strlen(net->ip)>15||strlen(net->bssid)!=17||!net->port||net->port>65535||!write)return -1;
 w->net=net;w->write=write;w->ctx=ctx;
 n=value(b,1,6);n+=value(b+n,2,0);
 if(net->mhz<3000)n+=value(b+n,3,1);      /* only 2.4 GHz here: say so, the default means 5 GHz */
 n+=value(b+n,4,net->mhz);return out(w,VERSION,b,n);}
static int start(struct aa_wifi *w){uint8_t b[32];size_t n=text(b,1,w->net->ip);n+=value(b+n,2,w->net->port);w->state=AA_W_START;return out(w,START,b,n);}
static int message(struct aa_wifi *w,unsigned id,const uint8_t *b,size_t n){
 uint8_t o[200];size_t k;int bad,rc;int64_t v;
 switch(id){
 case VERSION_SAID:v=find(b,n,4,0,&bad);if(bad)return -1;printf("android_wifi=version major=%d minor=%d status=%d\n",(int)find(b,n,1,0,&bad),(int)find(b,n,2,0,&bad),(int)v);
  if(v<0){w->status=(int)v;w->state=AA_W_REFUSED;return 0;}
  return w->state==AA_W_VERSION?start(w):0;
 case ASK_INFO:puts("android_wifi=asks_for_network");k=text(o,1,w->net->name);k+=text(o+k,2,w->net->password);k+=text(o+k,3,w->net->bssid);k+=value(o+k,4,(uint64_t)w->net->security);k+=value(o+k,5,0);
  rc=out(w,INFO,o,k);memset(o,0,sizeof o);if(!rc&&w->state<AA_W_TOLD)w->state=AA_W_TOLD;return rc;
 case START_SAID:case JOINED:v=find(b,n,id==JOINED?1:3,0,&bad);if(bad)return -1;w->status=(int)v;printf("android_wifi=%s status=%d\n",id==JOINED?"joined":"start_answer",(int)v);
  if(v<0)w->state=AA_W_REFUSED;else if(id==JOINED)w->state=AA_W_JOINED;
  return 0;
 case PING:return out(w,PONG,b,n);
 default:printf("android_wifi=message id=%u bytes=%u\n",id,(unsigned)n);return 0;}}
int aa_wifi_feed(struct aa_wifi *w,const uint8_t *b,size_t n){
 while(n){unsigned want=w->n<4?4:4+(w->b[0]<<8|w->b[1]);size_t k;
  if(want>sizeof w->b){puts("android_wifi=message_too_long");return -1;}
  k=want-w->n;if(k>n)k=n;memcpy(w->b+w->n,b,k);w->n+=(unsigned)k;b+=k;n-=k;
  if(w->n>=4&&w->n==4u+(w->b[0]<<8|w->b[1])){unsigned z=w->n-4;w->n=0;if(message(w,w->b[2]<<8|w->b[3],w->b+4,z))return -1;}}
 return 0;}
int aa_wifi_go_on(struct aa_wifi *w){return w->state==AA_W_VERSION?start(w):0;}
void aa_wifi_end(struct aa_wifi *w){memset(w,0,sizeof *w);}
