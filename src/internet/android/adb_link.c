/* SPDX-License-Identifier: GPL-3.0-or-later. See adb_link.h */
#include "adb_link.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MOST 4096u
#define N (PROXY_CONNECTIONS+1) /* the last one is for our own fetching of the map settings */
#define LATE 32
#define PIECE 16384u /* most that one USB transfer brings */
#define ROOM (3*PIECE)
#define C(a,b,c,d) ((uint32_t)(a)|(uint32_t)(b)<<8|(uint32_t)(c)<<16|(uint32_t)(d)<<24)
enum {CNXN=C('C','N','X','N'),AUTH=C('A','U','T','H'),OPEN=C('O','P','E','N'),OKAY=C('O','K','A','Y'),WRTE=C('W','R','T','E'),CLSE=C('C','L','S','E')};
struct stream {uint32_t local,remote;int used,open,ended,to_open,owed,waits;char what[180];
 uint8_t in[ROOM],out[MOST];size_t in_at,in_n,out_n;};
struct adb {
 struct adb_config f;enum adb_state state;struct stream s[N];uint32_t next;
 uint8_t head[24];size_t head_n;uint8_t body[MOST];size_t body_n,want;uint32_t cmd,a0,a1,sum;
 uint8_t token[20];int say_hello,say_sign,say_key,signs;
 struct {uint32_t local,remote;} late[LATE];unsigned late_n;
 uint8_t packet[24+MOST];size_t packet_n;int stage; /* 0 nothing, 1 head to send, 2 body to send */
};
static uint32_t get(const uint8_t *b){return b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static void put(uint8_t *b,uint32_t v){b[0]=(uint8_t)v;b[1]=(uint8_t)(v>>8);b[2]=(uint8_t)(v>>16);b[3]=(uint8_t)(v>>24);}
int adb_name_ok(const char *h){
 size_t i,n=h?strlen(h):0;if(!n||n>128||h[0]=='-'||h[0]=='.')return 0;
 for(i=0;i<n;i++)if(!((h[i]>='a'&&h[i]<='z')||(h[i]>='A'&&h[i]<='Z')||(h[i]>='0'&&h[i]<='9')||h[i]=='.'||h[i]=='-'))return 0;
 return 1;
}
static void message(struct adb *a,uint32_t cmd,uint32_t a0,uint32_t a1,const void *b,size_t n){
 uint32_t sum=0;size_t i;const uint8_t *p=b;for(i=0;i<n;i++)sum+=p[i];
 put(a->packet,cmd);put(a->packet+4,a0);put(a->packet+8,a1);put(a->packet+12,(uint32_t)n);put(a->packet+16,sum);put(a->packet+20,cmd^0xffffffffu);
 if(n)memcpy(a->packet+24,b,n);
 a->packet_n=n;a->stage=1;
}
static void drop_all(struct adb *a){int i;for(i=0;i<N;i++)if(a->s[i].used)a->s[i].ended=1;a->late_n=0;}
static void broken(struct adb *a){a->state=ADB_BROKEN;a->stage=0;drop_all(a);}
struct adb *adb_open(const struct adb_config *f){
 struct adb *a;if(!f||!f->usb_out||!f->sign||!f->public_key||strlen(f->public_key)+1>MOST)return NULL;
 if(!(a=calloc(1,sizeof *a)))return NULL;
 a->f=*f;a->state=ADB_ASKING;a->say_hello=1;return a;
}
enum adb_state adb_state(const struct adb *a){return a?a->state:ADB_OFF;}
void adb_close(struct adb *a){free(a);}
static struct stream *find(struct adb *a,uint32_t local){int i;for(i=0;i<N;i++)if(a->s[i].used&&a->s[i].local==local)return &a->s[i];return NULL;}
static void refuse(struct adb *a,uint32_t local,uint32_t remote){if(remote&&a->late_n<LATE){a->late[a->late_n].local=local;a->late[a->late_n++].remote=remote;}}
static void handle(struct adb *a){
 struct stream *s;
 switch(a->cmd){
 case CNXN: /* also after the phone starts again: nothing from before is still there */
  drop_all(a);a->say_sign=a->say_key=a->signs=0;
  a->state=a->body_n>=6&&!memcmp(a->body,"device",6)?ADB_ONLINE:ADB_BROKEN;return;
 case AUTH:
  if(a->a0!=1||a->body_n!=20)return;
  memcpy(a->token,a->body,20);a->state=ADB_ASKING;
  if(!a->signs++)a->say_sign=1;else if(a->signs==2)a->say_key=1;else a->state=ADB_WAITS_FOR_OWNER;
  return;
 case OKAY:
  if(!(s=find(a,a->a1))){refuse(a,a->a1,a->a0);return;}
  if(!s->open){s->remote=a->a0;s->open=1;}
  if(s->remote==a->a0)s->waits=0;
  return;
 case WRTE:
  s=find(a,a->a1);
  if(!s||!s->open||s->remote!=a->a0){refuse(a,a->a1,a->a0);return;}
  /* A phone should wait for our OKAY before it sends more, but the Mi 9 (Android 15) sends all it has at once */
  if(s->ended)return;
  if(s->in_at){memmove(s->in,s->in+s->in_at,s->in_n-s->in_at);s->in_n-=s->in_at;s->in_at=0;}
  if(a->body_n>ROOM-s->in_n){s->ended=1;return;}
  memcpy(s->in+s->in_n,a->body,a->body_n);s->in_n+=a->body_n;s->owed++;
  return;
 case CLSE:
  if((s=find(a,a->a1))&&(!a->a0||!s->remote||s->remote==a->a0))s->ended=1;
  return;
 default:return; /* unknown ones are skipped */
 }
}
int adb_room(const struct adb *a){int i;for(i=0;i<N;i++)if(a->s[i].used&&!a->s[i].ended&&ROOM-(a->s[i].in_n-a->s[i].in_at)<PIECE)return 0;return 1;}
void adb_usb_in(struct adb *a,const uint8_t *b,size_t n){
 while(a&&n&&a->state!=ADB_BROKEN){
  size_t k;
  if(a->head_n<24){
   k=24-a->head_n;if(k>n)k=n;
   memcpy(a->head+a->head_n,b,k);a->head_n+=k;b+=k;n-=k;
   if(a->head_n<24)return;
   a->cmd=get(a->head);a->a0=get(a->head+4);a->a1=get(a->head+8);a->want=get(a->head+12);a->sum=get(a->head+16);a->body_n=0;
   if(get(a->head+20)!=(a->cmd^0xffffffffu)||a->want>MOST){broken(a);return;}
  }
  k=a->want-a->body_n;if(k>n)k=n;
  memcpy(a->body+a->body_n,b,k);a->body_n+=k;b+=k;n-=k;
  if(a->body_n==a->want){a->head_n=0;handle(a);}
 }
}
static int next_message(struct adb *a){
 int i;uint8_t sig[256];
 if(a->say_hello){a->say_hello=0;message(a,CNXN,0x01000000,MOST,"host::",7);return 1;}
 if(a->say_sign){a->say_sign=0;if(a->f.sign(a->f.sign_ctx,a->token,sig)){broken(a);return 0;}message(a,AUTH,2,0,sig,256);return 1;}
 if(a->say_key){a->say_key=0;a->state=ADB_WAITS_FOR_OWNER;message(a,AUTH,3,0,a->f.public_key,strlen(a->f.public_key)+1);return 1;}
 if(a->state!=ADB_ONLINE)return 0;
 if(a->late_n){a->late_n--;message(a,CLSE,a->late[a->late_n].local,a->late[a->late_n].remote,NULL,0);return 1;}
 for(i=0;i<N;i++){struct stream *s=&a->s[(a->next+(unsigned)i)%N];
  if(!s->used||s->ended)continue;
  if(s->to_open){s->to_open=0;message(a,OPEN,s->local,0,s->what,strlen(s->what)+1);}
  else if(s->owed&&s->open&&ROOM-(s->in_n-s->in_at)>=PIECE+MOST){s->owed--;message(a,OKAY,s->local,s->remote,NULL,0);}
  else if(s->open&&!s->waits&&s->out_n){message(a,WRTE,s->local,s->remote,s->out,s->out_n);s->out_n=0;s->waits=1;}
  else continue;
  a->next++;return 1;}
 return 0;
}
void adb_step(struct adb *a){
 int most=8,r;
 while(a&&a->state!=ADB_BROKEN&&most--){
  if(!a->stage&&!next_message(a))return;
  if(a->stage==1){r=a->f.usb_out(a->f.ctx,a->packet,24);if(r<0){broken(a);return;}if(!r)return;a->stage=a->packet_n?2:0;}
  if(a->stage==2){r=a->f.usb_out(a->f.ctx,a->packet+24,a->packet_n);if(r<0){broken(a);return;}if(!r)return;a->stage=0;}
 }
}
static int op_dial(void *v,int id,const char *host,unsigned port){
 struct adb *a=v;struct stream *s;if(id<0||id>=N||a->state!=ADB_ONLINE||!port||port>65535||!adb_name_ok(host))return -1;
 s=&a->s[id];if(s->used)return -1;
 memset(s,0,sizeof *s);s->used=1;s->local=(a->next=(a->next+1)&0xffffff)*16+(unsigned)id+1;s->to_open=1;
 snprintf(s->what,sizeof s->what,"exec:nc %s %u 2>/dev/null",host,port);return 0;
}
static int op_state(void *v,int id){struct stream *s=&((struct adb *)v)->s[id];return s->ended&&!s->in_n?-1:s->open?1:0;}
static int op_send(void *v,int id,const uint8_t *b,size_t n){
 struct stream *s=&((struct adb *)v)->s[id];if(s->ended)return -1;if(!s->open||s->out_n)return 0;
 if(n>MOST)n=MOST;
 if(!(n%64))n--; /* never a whole number of USB packets: the phone would wait for the end */
 memcpy(s->out,b,n);s->out_n=n;return (int)n;
}
static int op_recv(void *v,int id,uint8_t *b,size_t n){
 struct stream *s=&((struct adb *)v)->s[id];size_t k=s->in_n-s->in_at;if(!s->in_n)return s->ended?-1:0;
 if(k>n)k=n;
 memcpy(b,s->in+s->in_at,k);s->in_at+=k;if(s->in_at==s->in_n)s->in_at=s->in_n=0;
 return (int)k;
}
static void op_close(void *v,int id){struct adb *a=v;struct stream *s=&a->s[id];if(s->open&&!s->ended)refuse(a,s->local,s->remote);s->used=0;}
void adb_ops(struct adb *a,struct proxy_ops *o){o->ctx=a;o->dial=op_dial;o->state=op_state;o->send=op_send;o->recv=op_recv;o->close=op_close;}
