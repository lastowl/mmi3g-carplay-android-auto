/* SPDX-License-Identifier: GPL-3.0-or-later. See earth_answers.h */
#include "earth_answers.h"
#include "earth_root.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define HEAD 4352                /* as much as the proxy can hand over */
#define BODY 512                 /* longest sign-in question */
#define ROOT_MAX 131072u
#define AUTH_MAX 1024
#define FETCH_MS 25000u
#define FRESH_MS (6u*3600u*1000u)
#define AGAIN_MS 3000u           /* after a failed fetch */
enum {FREE,ASKED,WAIT_ROOT,ANSWER,PASS,READ_STATUS,STREAM,TUNNEL};
struct ask {
 int stage,dialed,joined,over;uint8_t head[HEAD];size_t n,at;    /* the question; in PASS: what still has to go out */
 uint8_t *text;size_t text_n,text_at;                     /* our answer */
};
struct earth {
 struct earth_config c;struct ask a[PROXY_CONNECTIONS];struct earth_numbers num;
 uint8_t auth[2][AUTH_MAX];size_t auth_n[2];
 uint8_t *root;size_t root_n;uint64_t root_at,failed_at,began,now;int waiting,online;
 uint8_t *got;size_t got_n;size_t sent;int fetching;
};
static size_t load(const char *path,uint8_t *b){
 FILE *f;size_t n;if(!path||!(f=fopen(path,"rb")))return 0;
 n=fread(b,1,AUTH_MAX,f);if(n==AUTH_MAX)n=0;
 fclose(f);return n;
}
struct earth *earth_open(const struct earth_config *c){
 struct earth *e;if(!c||!c->server||!c->name||!c->net.dial||strlen(c->server)>100||!(e=calloc(1,sizeof *e)))return NULL;
 e->c=*c;e->auth_n[0]=load(c->auth1,e->auth[0]);e->auth_n[1]=load(c->auth2,e->auth[1]);return e;
}
static int answer(struct ask *a,const char *status,const uint8_t *b,size_t n){
 char h[160];int k=snprintf(h,sizeof h,"HTTP/1.1 %s\r\nContent-Type: application/octet-stream\r\nContent-Length: %lu\r\nConnection: close\r\n\r\n",status,(unsigned long)n);
 if(!(a->text=malloc((size_t)k+n)))return -1;
 memcpy(a->text,h,(size_t)k);if(n)memcpy(a->text+k,b,n);
 a->text_n=(size_t)k+n;a->text_at=0;a->stage=ANSWER;return 0;
}
static void be32(uint8_t *p,uint32_t v){p[0]=(uint8_t)(v>>24);p[1]=(uint8_t)(v>>16);p[2]=(uint8_t)(v>>8);p[3]=(uint8_t)v;}
/* Our own sign-in answers: no session of anybody else. Short: question number and zeros. Long (49-byte question):
 * the same shape the map client takes from the old sign-in server, with a plain token of our own (valid base64, 78 bytes). */
static int own_answer(struct ask *a,int longform,uint8_t question){
 static const char tok[]="bW1pM2ctY2FycGxheS1hbmRyb2lkLWF1dG86IG93biBzaWduLWluIGFuc3dlciwgbm8gR29vZ2xlIHNlc3Npb24uLi4uLi4uLi4uLi4u";
 uint8_t b[136];memset(b,0,sizeof b);
 if(!longform){b[0]=question;return answer(a,"200 OK",b,16);}
 be32(b,600);be32(b+4,104);memcpy(b+8,tok,104);be32(b+112,990);be32(b+116,990);
 return answer(a,"200 OK",b,sizeof b);
}
static size_t head_end(const uint8_t *b,size_t n){size_t i;for(i=3;i<n;i++)if(b[i]=='\n'&&b[i-1]=='\r'&&b[i-2]=='\n'&&b[i-3]=='\r')return i+1;return 0;}
static int low(int c){return c>='A'&&c<='Z'?c+32:c;}
/* the number behind a header line, -1 = not there, -2 = nonsense */
static long header(const uint8_t *b,size_t n,const char *name){
 size_t i,k,l=strlen(name);long v;int any;
 for(i=0;i+2+l<n;i++)if(b[i]=='\r'&&b[i+1]=='\n'){
  for(k=0;k<l&&low(b[i+2+k])==name[k];k++);
  if(k<l)continue;
  for(k+=i+2;k<n&&b[k]==' ';k++);
  for(v=0,any=0;k<n&&b[k]>='0'&&b[k]<='9';k++){v=v*10+b[k]-'0';any=1;if(v>100000000)return -2;}
  return any&&k<n&&(b[k]=='\r'||b[k]==' ')?v:-2;}
 return -1;
}
static int is(const struct ask *a,const char *s){ /* the path ends there or goes on with ? */
 size_t l=strlen(s);return a->n>l&&!memcmp(a->head,s,l)&&(a->head[l]==' '||a->head[l]=='?');
}
/* Only forward the Earth data formats used by GEMMI. No form decoding, query
 * extensions, identifiers or credentials. '+' joins requests in one batch. */
static int map_target(const uint8_t *p,size_t n){
 static const char prefix[]="/flatfile?";
 size_t k=sizeof prefix-1;
 if(n<=k||memcmp(p,prefix,k))return 0;
 for(;;){
  uint8_t type;size_t first;
  if(n-k>=4&&!memcmp(p+k,"q2-0",4)){type='q';k+=4;}
  else if(n-k>=4&&!memcmp(p+k,"f1-0",4)){type='i';k+=4;}
  else if(n-k>=5&&!memcmp(p+k,"f1c-0",5)){type='t';k+=5;}
  else return 0;
  while(k<n&&p[k]>='0'&&p[k]<='3')k++;
  if(n-k<4||p[k]!='-'||p[k+1]!=type||p[k+2]!='.')return 0;
  k+=3;first=k;
  while(k<n&&p[k]>='0'&&p[k]<='9')k++;
  if(k==first||k-first>10)return 0;
  if(k==n)return 1;
  if(p[k]!='+')return n-k==4&&!memcmp(p+k,"&v=1",4);
  k++;
 }
}
/* Build the outgoing request from the validated path and configured server. */
static int plain_question(struct earth *e,struct ask *a){
 char q[1200];size_t k=4;int n;
 while(k<a->n&&a->head[k]>' '&&a->head[k]<127)k++;
 if(k>=a->n||a->head[k]!=' '||k>1000||!map_target(a->head+4,k-4))return -1;
 n=snprintf(q,sizeof q,"%.*s HTTP/1.1\r\nHost: %s\r\nUser-Agent: map-client/1.0\r\nAccept: */*\r\nConnection: close\r\n\r\n",(int)k,(const char *)a->head,e->c.server);
 if(n<0||(size_t)n>=sizeof q)return -1;
 memcpy(a->head,q,(size_t)n);a->n=(size_t)n;return 0;
}
static void decide(struct earth *e,int i){
 struct ask *a=&e->a[i];size_t end=head_end(a->head,a->n);long want;int k,bad=0;
 if(!end){if(a->n==HEAD)bad=answer(a,"431 Request Header Fields Too Large",NULL,0);if(bad)a->over=1;return;}
 if(is(a,"GET /dbRoot.v5")){
  if(e->root&&e->now-e->root_at<FRESH_MS){e->num.roots++;bad=answer(a,"200 OK",e->root,e->root_n);}
  else a->stage=WAIT_ROOT;
 }else if(is(a,"POST /geauth")){
  want=header(a->head,end,"content-length:");
  if(want<0||want>BODY)bad=answer(a,"400 Bad Request",NULL,0);
  else if(a->n-end<(size_t)want)return;
  else{k=want>=49;
   if(!want)bad=answer(a,"400 Bad Request",NULL,0);
   else if(!e->auth_n[k]){e->num.signins++;bad=own_answer(a,k,a->head[end]);} /* our own */
   else{e->num.signins++;bad=answer(a,"200 OK",e->auth[k],e->auth_n[k]);}}
 }else if(is(a,"GET /flatfile")){
  if(plain_question(e,a)){e->num.refused++;bad=answer(a,"400 Bad Request",NULL,0);}
  else if(e->c.net.dial(e->c.net.ctx,i,e->c.server,80)){e->num.failed++;bad=answer(a,"502 Bad Gateway",NULL,0);}
  else{a->dialed=1;a->stage=PASS;a->at=0;e->num.passed++;}
 }else{e->num.refused++;bad=answer(a,"404 Not Found",NULL,0);}
 if(bad)a->over=1;
}
/* ---- the settings file ---- */
static void fetch_end(struct earth *e){if(e->fetching){e->fetching=0;e->c.net.close(e->c.net.ctx,e->c.own);}free(e->got);e->got=NULL;e->got_n=0;}
static int fetched(struct earth *e){
 size_t end=head_end(e->got,e->got_n),n;long said;uint8_t *o;
 if(!end||e->got_n<12||memcmp(e->got,"HTTP/1.",7)||memcmp(e->got+8," 200",4))return -1;
 n=e->got_n-end;said=header(e->got,end,"content-length:");if(said==-2||(said>=0&&(size_t)said!=n))return -1;
 if(earth_root_names(e->got+end,n,e->c.name,&o,&n))return -1;
 free(e->root);e->root=o;e->root_n=n;e->root_at=e->now;e->num.version=earth_root_version(o,n);return 0;
}
/* whole answer here? The server may keep the connection open although asked not to */
static int complete(const struct earth *e){
 size_t end=head_end(e->got,e->got_n);long said;if(!end)return 0;
 said=header(e->got,end,"content-length:");return said>=0&&e->got_n-end>=(size_t)said;
}
void earth_step(struct earth *e,uint64_t now,int online){
 int i,k,rc=0,tried=0;char q[256];size_t n;if(!e)return;
 e->now=now;e->online=online;
 for(e->waiting=0,i=0;i<PROXY_CONNECTIONS;i++)e->waiting+=e->a[i].stage==WAIT_ROOT;
 if(!e->fetching){
  if(!e->waiting)return;
  tried=online&&(!e->failed_at||now-e->failed_at>=AGAIN_MS);
  if(tried&&(e->got=malloc(ROOT_MAX))!=NULL&&
     !e->c.net.dial(e->c.net.ctx,e->c.own,e->c.server,80)){e->fetching=1;e->sent=0;e->got_n=0;e->began=now;return;}
  free(e->got);e->got=NULL;rc=-1;
 }else{
  k=e->c.net.state(e->c.net.ctx,e->c.own);
  if(k<0||!online||now-e->began>FETCH_MS)rc=-1;
  else if(k){
   n=(size_t)snprintf(q,sizeof q,"GET /dbRoot.v5 HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n",e->c.server);
   if(e->sent<n){k=e->c.net.send(e->c.net.ctx,e->c.own,(const uint8_t *)q+e->sent,n-e->sent);if(k<0)rc=-1;else e->sent+=(size_t)k;}
   if(!rc)for(;;){
    if(e->got_n==ROOT_MAX){rc=-1;break;}
    k=e->c.net.recv(e->c.net.ctx,e->c.own,e->got+e->got_n,ROOT_MAX-e->got_n);
    if(k>0)e->got_n+=(size_t)k;
    if(k<0||(k>0&&complete(e))){rc=fetched(e)?-1:1;break;}
    if(!k)break;
   }
  }
  if(rc)fetch_end(e);
  tried=1;
 }
 if(!rc)return;
 if(rc<0&&tried){e->failed_at=now;e->num.failed++;}else if(rc>0)e->failed_at=0;
 /* an older file is better than none */
 for(i=0;i<PROXY_CONNECTIONS;i++){struct ask *a=&e->a[i];if(a->stage!=WAIT_ROOT)continue;
  if(e->root){e->num.roots++;k=answer(a,"200 OK",e->root,e->root_n);}else k=answer(a,"502 Bad Gateway",NULL,0);
  if(k)a->over=1;}
}
/* ---- the proxy's side ---- */
const char *const update_hosts[]={"github.com","release-assets.githubusercontent.com","objects.githubusercontent.com",NULL};
static struct ask *of(void *v,int i){struct earth *e=v;return i>=0&&i<PROXY_CONNECTIONS?&e->a[i]:NULL;}
static int op_dial(void *v,int i,const char *h,unsigned port){
 struct ask *a=of(v,i);struct earth *e=v;if(!a||a->stage!=FREE)return -1;
 if(port==443){ /* not for the map: our own look for a newer version, to the servers it needs and no others. Bytes go through as they are */
  if(proxy_host_allowed(update_hosts,h)||e->c.net.dial(e->c.net.ctx,i,h,port))return -1;
  a->stage=TUNNEL;a->n=a->at=0;a->over=a->joined=0;a->dialed=1;return 0;}
 if(port!=80)return -1;
 a->stage=ASKED;a->n=a->at=0;a->over=a->dialed=a->joined=0;return 0;
}
static int op_state(void *v,int i){struct ask *a=of(v,i);struct earth *e=v;if(a&&a->stage==TUNNEL)return e->c.net.state(e->c.net.ctx,i);return !a||a->stage==FREE?-1:1;}
static int op_send(void *v,int i,const uint8_t *b,size_t n){
 struct earth *e=v;struct ask *a=of(v,i);
 if(!a||a->stage==FREE||a->over)return -1;
 if(a->stage==TUNNEL)return e->c.net.send(e->c.net.ctx,i,b,n);
 if(a->stage!=ASKED)return (int)n;            /* a question without a body: anything more is not for the server */
 if(n>HEAD-a->n)n=HEAD-a->n;
 memcpy(a->head+a->n,b,n);a->n+=n;decide(e,i);return (int)n;
}
static int op_recv(void *v,int i,uint8_t *b,size_t n){
 struct earth *e=v;struct ask *a=of(v,i);int k;
 if(!a||a->stage==FREE||a->over)return -1;
 if(a->stage==TUNNEL)return e->c.net.recv(e->c.net.ctx,i,b,n);
 if(a->stage==PASS){
  k=a->joined?1:e->c.net.state(e->c.net.ctx,i);if(!k)return 0; /* asked only until it is open: later -1 is the normal end */
  if(k<0){a->dialed=0;e->c.net.close(e->c.net.ctx,i);e->num.failed++;if(answer(a,"502 Bad Gateway",NULL,0))return -1;}
  else{
   a->joined=1;if(a->at<a->n){k=e->c.net.send(e->c.net.ctx,i,a->head+a->at,a->n-a->at);if(k<0)return -1;a->at+=(size_t)k;}
   if(a->at<a->n)return 0;
   a->stage=READ_STATUS;a->n=a->at=0;
  }
 }
 /* Hold just the status prefix in the now unused request buffer. Never give
  * GEMMI a redirect to follow outside the loopback listener. The viewer can
  * still see normal map data and the server's 4xx/5xx error responses. */
 if(a->stage==READ_STATUS){
  k=e->c.net.recv(e->c.net.ctx,i,a->head+a->n,12-a->n);
  if(k==0)return 0;
  if(k>0){a->n+=(size_t)k;if(a->n<12)return 0;}
  if(k<0||memcmp(a->head,"HTTP/1.",7)||(a->head[7]!='0'&&a->head[7]!='1')||a->head[8]!=' '||
     (a->head[9]!='2'&&a->head[9]!='4'&&a->head[9]!='5')||
     a->head[10]<'0'||a->head[10]>'9'||a->head[11]<'0'||a->head[11]>'9'){
   a->dialed=0;e->c.net.close(e->c.net.ctx,i);e->num.failed++;
   if(answer(a,"502 Bad Gateway",NULL,0))return -1;
  }else a->stage=STREAM;
 }
 if(a->stage==STREAM){
  if(a->at==a->n)return e->c.net.recv(e->c.net.ctx,i,b,n);
  if(n>a->n-a->at)n=a->n-a->at;
  memcpy(b,a->head+a->at,n);a->at+=n;return (int)n;
 }
 if(a->stage!=ANSWER)return 0;
 if(a->text_at==a->text_n)return -1;
 if(n>a->text_n-a->text_at)n=a->text_n-a->text_at;
 memcpy(b,a->text+a->text_at,n);a->text_at+=n;return (int)n;
}
static void op_close(void *v,int i){
 struct earth *e=v;struct ask *a=of(v,i);if(!a)return;
 if(a->dialed)e->c.net.close(e->c.net.ctx,i);
 free(a->text);a->text=NULL;a->dialed=0;a->stage=FREE;
}
void earth_ops(struct earth *e,struct proxy_ops *o){o->ctx=e;o->dial=op_dial;o->state=op_state;o->send=op_send;o->recv=op_recv;o->close=op_close;}
void earth_count(const struct earth *e,struct earth_numbers *n){if(e&&n)*n=e->num;}
void earth_close(struct earth *e){int i;if(!e)return;for(i=0;i<PROXY_CONNECTIONS;i++)op_close(e,i);fetch_end(e);free(e->root);free(e);}
