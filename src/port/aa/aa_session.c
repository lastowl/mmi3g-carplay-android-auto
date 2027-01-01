/* SPDX-License-Identifier: GPL-3.0-or-later. See aa_session.h */
#include "aa_session.h"
#include "aa_tls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FIRST 1
#define LAST 2
#define CONTROL 4
#define SECRET 8
#define PART 0x3f00            /* plain bytes in one frame */
#define MOST (2u<<20)          /* no message of this protocol is near this */
struct join {uint8_t *b;size_t n,room;int open,control;};
struct aa_session {
 struct aa_ops ops;struct aa_settings set;SSL_CTX *ctx;SSL *ssl;BIO *in,*out;
 int secure,ready,ended,front,driving_wanted,night_wanted,location_can,location_offered,location_wanted;int32_t stream[AA_CHANNELS];int running[AA_CHANNELS];
 struct join join[AA_CHANNELS];uint8_t *raw;size_t have,raw_room;uint8_t plain[0x4100],wire[0x4800];
 uint64_t last_heard,last_ping;int clock_set;
};
/* ---- the few kinds of protobuf fields used here ---- */
struct pb {uint8_t b[1024];size_t n;int bad;};
static void pb_byte(struct pb *p,unsigned v){if(p->n<sizeof p->b)p->b[p->n++]=(uint8_t)v;else p->bad=1;}
static void pb_num(struct pb *p,uint64_t v){while(v>127){pb_byte(p,(unsigned)(v&127)|128);v>>=7;}pb_byte(p,(unsigned)v);}
static void pb_int(struct pb *p,int field,uint64_t v){pb_num(p,(uint64_t)field<<3);pb_num(p,v);}
static void pb_data(struct pb *p,int field,const void *d,size_t n){size_t i;pb_num(p,(uint64_t)field<<3|2);pb_num(p,n);for(i=0;i<n;i++)pb_byte(p,((const uint8_t *)d)[i]);}
static void pb_text(struct pb *p,int field,const char *t){pb_data(p,field,t,strlen(t));}
static void pb_sub(struct pb *p,int field,const struct pb *q){if(q->bad)p->bad=1;pb_data(p,field,q->b,q->n);}
static int pb_read(const uint8_t **p,const uint8_t *end,uint64_t *v){int s=0;*v=0;while(*p<end&&s<64){uint8_t c=*(*p)++;*v|=(uint64_t)(c&127)<<s;if(!(c&128))return 0;s+=7;}return -1;}
/* the number in one field; `none` when it is not there or the message is damaged */
static uint64_t pb_get(const uint8_t *p,size_t n,int field,uint64_t none){
 const uint8_t *end=p+n;uint64_t k,v,r=none;
 while(p<end){
  if(pb_read(&p,end,&k))return none;
  switch(k&7){
  case 0:if(pb_read(&p,end,&v))return none;if((k>>3)==(uint64_t)field)r=v;break;
  case 1:if(end-p<8)return none;p+=8;break;
  case 2:if(pb_read(&p,end,&v)||v>(uint64_t)(end-p))return none;p+=v;break;
  case 5:if(end-p<4)return none;p+=4;break;
  default:return none;}
 }
 return r;
}
/* ---- frames ---- */
static void say(struct aa_session *s,const char *w,int v){if(s->ops.event)s->ops.event(s->ops.ctx,w,v);}
static int fail(struct aa_session *s,const char *w,int v){if(!s->ended)say(s,w,v);s->ended=-1;return -1;}
static int put(struct aa_session *s,int ch,int flags,unsigned id,const void *body,size_t n){
 size_t total=n+2,at=0;
 if(s->ended<0)return -1;
 while(at<total){
  size_t part=total-at>PART?PART:total-at,head,size;int f=flags|(at?0:FIRST)|(at+part==total?LAST:0);uint8_t *w=s->wire;
  size_t i=0;
  for(;i<part&&at+i<2;i++)s->plain[i]=(uint8_t)(at+i?id:id>>8);
  if(i<part)memcpy(s->plain+i,(const uint8_t *)body+at+i-2,part-i);
  head=(f&(FIRST|LAST))==FIRST?8:4;
  if(flags&SECRET){
   if(SSL_write(s->ssl,s->plain,(int)part)!=(int)part)return fail(s,"encrypt",1);
   size=(size_t)BIO_ctrl_pending(s->out);
   if(size>sizeof s->wire-head||BIO_read(s->out,w+head,(int)size)!=(int)size)return fail(s,"encrypt",2);
  }else{size=part;memcpy(w+head,s->plain,part);}
  w[0]=(uint8_t)ch;w[1]=(uint8_t)f;w[2]=(uint8_t)(size>>8);w[3]=(uint8_t)size;
  if(head==8){w[4]=(uint8_t)(total>>24);w[5]=(uint8_t)(total>>16);w[6]=(uint8_t)(total>>8);w[7]=(uint8_t)total;}
  if(s->ops.send(s->ops.ctx,w,head+size))return fail(s,"usb_write",0);
  at+=part;
 }
 return 0;
}
static int tell(struct aa_session *s,int ch,unsigned id,const struct pb *p){return p->bad?fail(s,"message_too_long",(int)id):put(s,ch,SECRET|(ch&&id<0x8000&&id>1?CONTROL:0),id,p->b,p->n);}
static int number(struct aa_session *s,int ch,unsigned id,int field,uint64_t v){struct pb p={{0},0,0};pb_int(&p,field,v);return tell(s,ch,id,&p);}
/* ---- TLS inside the control channel ---- */
static int shake(struct aa_session *s){
 uint8_t b[4096];int r=SSL_do_handshake(s->ssl),e=r==1?0:SSL_get_error(s->ssl,r),n;
 while((n=(int)BIO_ctrl_pending(s->out))>0){if(n>(int)sizeof b)n=sizeof b;n=BIO_read(s->out,b,n);if(n<=0||put(s,AA_CONTROL,0,3,b,(size_t)n))return -1;}
 if(r==1){static const uint8_t ok[2]={8,0};s->secure=1;say(s,"secure",0);return put(s,AA_CONTROL,0,4,ok,2);}
 return e==SSL_ERROR_WANT_READ?0:fail(s,"tls",e);
}
/* ---- what the car offers ---- */
#include "navfile.h"
static void sound_offer(struct pb *all,int ch,int type,int rate,int channels){
 struct pb a={{0},0,0},f={{0},0,0},c={{0},0,0};
 pb_int(&f,1,(uint64_t)rate);pb_int(&f,2,16);pb_int(&f,3,(uint64_t)channels);
 pb_int(&a,1,1);pb_int(&a,2,(uint64_t)type);pb_sub(&a,3,&f);pb_int(&a,5,1);
 pb_int(&c,1,(uint64_t)ch);pb_sub(&c,3,&a);pb_sub(all,1,&c);
}
static int offer(struct aa_session *s){
 static const int keys[]={AA_KEY_HOME,AA_KEY_BACK,AA_KEY_UP,AA_KEY_DOWN,AA_KEY_LEFT,AA_KEY_RIGHT,AA_KEY_ENTER,AA_KEY_VOICE,AA_KEY_PLAY_PAUSE,AA_KEY_NEXT,AA_KEY_PREV,AA_KEY_PLAY,AA_KEY_PAUSE,65536};
 struct pb all={{0},0,0};unsigned i;
 {struct pb v={{0},0,0},a={{0},0,0},c={{0},0,0};
  pb_int(&v,1,1);
  /* pictures a second: 1 asks for 60 and 2 for 30 (aasdk names them the other way round; another project found this in a car).
   * 60 would only cost decoding time here */
  {const char *r=getenv("MMI_ANDROID_FPS");int sixty=r&&!strcmp(r,"60");pb_int(&v,2,sixty?1:2);printf("android_asked_fps=%d\n",sixty?60:30);}
  pb_int(&v,3,(uint64_t)s->set.margin_w);pb_int(&v,4,(uint64_t)s->set.margin_h);pb_int(&v,5,(uint64_t)(s->set.dpi?s->set.dpi:140));
  pb_int(&a,1,3);pb_sub(&a,4,&v);pb_int(&a,5,1);pb_int(&c,1,AA_VIDEO);pb_sub(&c,3,&a);pb_sub(&all,1,&c);}
 sound_offer(&all,AA_MUSIC,3,48000,2);sound_offer(&all,AA_SPEECH,1,16000,1);sound_offer(&all,AA_SYSTEM,2,16000,1);
 {struct pb f={{0},0,0},a={{0},0,0},c={{0},0,0};pb_int(&f,1,16000);pb_int(&f,2,16);pb_int(&f,3,1);pb_int(&a,1,1);pb_sub(&a,2,&f);pb_int(&c,1,AA_MIC);pb_sub(&c,5,&a);pb_sub(&all,1,&c);}
 {struct pb a={{0},0,0},c={{0},0,0};for(i=0;i<sizeof keys/sizeof *keys;i++)pb_int(&a,1,(uint64_t)keys[i]);pb_int(&c,1,AA_INPUT);pb_sub(&c,4,&a);pb_sub(&all,1,&c);}
 {struct pb n={{0},0,0},d={{0},0,0},a={{0},0,0},c={{0},0,0};pb_int(&n,1,10);pb_int(&d,1,13);pb_sub(&a,1,&d);pb_sub(&a,1,&n);
  if((s->location_offered=s->location_can)){struct pb l={{0},0,0};pb_int(&l,1,1);pb_sub(&a,1,&l);}say(s,"location_offered",s->location_offered);
  pb_int(&c,1,AA_SENSOR);pb_sub(&c,2,&a);pb_sub(&all,1,&c);}
 if(navfile_on()){struct pb a={{0},0,0},c={{0},0,0};navfile_start();pb_int(&a,1,1000);pb_int(&a,2,2);pb_int(&c,1,AA_NAV);pb_sub(&c,8,&a);pb_sub(&all,1,&c);puts("nav_offered=1");}
 pb_text(&all,2,"MMI 3G+");pb_text(&all,3,"MMI 3G+");pb_text(&all,4,"2014");pb_text(&all,5,"0");pb_int(&all,6,!s->set.right_hand_drive);
 pb_text(&all,7,"Independent project");pb_text(&all,8,"MMI 3G+ add-on");pb_text(&all,9,"1");pb_text(&all,10,"1.0");pb_int(&all,11,0);
 return tell(s,AA_CONTROL,6,&all);
}
static int sensor(struct aa_session *s,int field,uint64_t v){struct pb i={{0},0,0},p={{0},0,0};pb_int(&i,1,v);pb_sub(&p,field,&i);return tell(s,AA_SENSOR,0x8003,&p);}
static int focus(struct aa_session *s,int unasked){struct pb p={{0},0,0};pb_int(&p,1,s->front?1:2);pb_int(&p,2,(uint64_t)unasked);return tell(s,AA_VIDEO,0x8008,&p);}
static int acknowledge(struct aa_session *s,int ch){struct pb p={{0},0,0};pb_int(&p,1,(uint64_t)(int64_t)s->stream[ch]);pb_int(&p,2,1);return tell(s,ch,0x8004,&p);}
static void quiet(struct aa_session *s){int c;for(c=AA_MUSIC;c<=AA_SYSTEM;c++)if(s->running[c]){s->running[c]=0;if(s->ops.sound_state)s->ops.sound_state(s->ops.ctx,c,0);}if(s->running[AA_MIC]){s->running[AA_MIC]=0;if(s->ops.mic)s->ops.mic(s->ops.ctx,0);}}
static int control(struct aa_session *s,unsigned id,const uint8_t *b,size_t n){
 switch(id){
 case 2:if(n>=6&&(b[4]||b[5]))return fail(s,"version_refused",b[4]<<8|b[5]);say(s,"version",n>=4?b[0]<<24|b[1]<<16|b[2]<<8|b[3]:0);return shake(s);
 case 3:if(s->secure)return 0;if(n>65536||BIO_write(s->in,b,(int)n)!=(int)n)return fail(s,"tls",-1);return shake(s);
 case 5:say(s,"phone_asks_services",0);return offer(s);
 case 0x0b:{struct pb p={{0},0,0};pb_int(&p,1,pb_get(b,n,1,0));return tell(s,0,0x0c,&p);}
 case 0x0d:return number(s,0,0x0e,1,2);
 case 0x0f:number(s,0,0x10,1,0);{struct pb p={{0},0,0};(void)p;}say(s,"phone_goodbye",(int)pb_get(b,n,1,0));quiet(s);s->ended=1;return 1;
 case 0x12:{int want=(int)pb_get(b,n,1,0);say(s,"audio_focus",want);return number(s,0,0x13,1,want==4?3:want==2||want==3?2:1);}
 default:return 0;}
}
static int channel(struct aa_session *s,int ch,unsigned id,const uint8_t *b,size_t n,int is_control){
 if(is_control&&id==7)return number(s,ch,8,1,0);
 if(is_control)return 0;
 if(ch==AA_INPUT)return id==0x8002?number(s,ch,0x8003,1,0):0;
 if(ch==AA_NAV){navfile_message(1,id,b,n);return 0;}
 if(ch==AA_SENSOR){
  int type;if(id!=0x8001)return 0;
  type=(int)pb_get(b,n,1,0);if(number(s,ch,0x8002,1,0))return -1;
  /* restricted until something in the car proves that it stands still: no typing or set-up while driving */
  if(type==13)return sensor(s,13,31);
  if(type==1&&s->location_offered){s->location_wanted=1;say(s,"location_wanted",1);return 0;}
  if(type==10){s->night_wanted=1;return sensor(s,10,(uint64_t)!!s->set.night);}
  return 0;
 }
 switch(id){
 case 0x0000:case 0x0001:{
  uint64_t ts=0;int i;
  if(id==0){if(n<8)return fail(s,"short_media",ch);for(i=0;i<8;i++)ts=ts<<8|b[i];b+=8;n-=8;}
  if(ch==AA_VIDEO){if(s->ops.video&&s->ops.video(s->ops.ctx,b,n,ts))return fail(s,"picture",0);}
  else if(ch==AA_MIC)return 0;
  else if(s->running[ch]&&s->ops.sound)s->ops.sound(s->ops.ctx,ch,b,n,ts);
  return acknowledge(s,ch);}
 case 0x8000:{struct pb p={{0},0,0};pb_int(&p,1,2);pb_int(&p,2,ch==AA_VIDEO?(s->set.air?4:2):s->set.air?16:4);pb_int(&p,3,0);if(tell(s,ch,0x8003,&p))return -1;if(ch==AA_VIDEO){s->ready=1;say(s,"ready",0);return focus(s,0);}return 0;}
 case 0x8001:s->stream[ch]=(int32_t)pb_get(b,n,1,0);if(!s->running[ch]){s->running[ch]=1;if(ch!=AA_VIDEO&&ch!=AA_MIC&&s->ops.sound_state)s->ops.sound_state(s->ops.ctx,ch,1);}return 0;
 case 0x8002:if(s->running[ch]){s->running[ch]=0;if(ch!=AA_VIDEO&&ch!=AA_MIC&&s->ops.sound_state)s->ops.sound_state(s->ops.ctx,ch,0);}return 0;
 case 0x8005:if(ch==AA_MIC){int on=pb_get(b,n,1,0)!=0;struct pb p={{0},0,0};pb_int(&p,1,0);pb_int(&p,2,0);if(tell(s,ch,0x8006,&p))return -1;if(on!=s->running[ch]){s->running[ch]=on;if(s->ops.mic)s->ops.mic(s->ops.ctx,on);}}return 0;
 case 0x8007:if(ch==AA_VIDEO){int mode=(int)pb_get(b,n,2,0);say(s,"phone_wants_screen",mode);/* its own exit: back to the MMI */if(mode==2)s->front=0;return focus(s,0);}return 0;
 default:return 0;}
}
static int message(struct aa_session *s,int ch,int is_control,const uint8_t *b,size_t n){
 unsigned id;if(n<2)return fail(s,"short_message",ch);
 id=(unsigned)b[0]<<8|b[1];
 return ch==AA_CONTROL?control(s,id,b+2,n-2):channel(s,ch,id,b+2,n-2,is_control);
}
static int room(struct join *j,size_t more){
 if(j->n+more>MOST)return -1;
 if(j->n+more>j->room){size_t want=(j->n+more)*2;uint8_t *q;if(want<8192)want=8192;q=realloc(j->b,want);if(!q)return -1;j->b=q;j->room=want;}
 return 0;
}
static int frame(struct aa_session *s,int ch,int f,const uint8_t *b,size_t n){
 struct join *j;int r;
 if(ch>=AA_CHANNELS)return 0;
 j=&s->join[ch];
 if(f&FIRST){j->n=0;j->open=1;j->control=!!(f&CONTROL);}
 else if(!j->open)return fail(s,"frame_without_start",ch);
 if(f&SECRET){
  if(!s->secure)return fail(s,"secret_too_early",ch);
  if(BIO_write(s->in,b,(int)n)!=(int)n)return fail(s,"decrypt",0);
  for(;;){
   if(room(j,16384))return fail(s,"message_too_long",ch);
   r=SSL_read(s->ssl,j->b+j->n,16384);
   if(r>0){j->n+=(size_t)r;continue;}
   if(SSL_get_error(s->ssl,r)==SSL_ERROR_WANT_READ)break;
   return fail(s,"decrypt",SSL_get_error(s->ssl,r));
  }
 }else{
  /* once the link is secret only the control channel's first messages may be open */
  if(s->secure&&ch)return fail(s,"open_message",ch);
  if(room(j,n))return fail(s,"message_too_long",ch);
  memcpy(j->b+j->n,b,n);j->n+=n;
 }
 if(!(f&LAST))return 0;
 j->open=0;return message(s,ch,j->control,j->b,j->n);
}
int aa_feed(struct aa_session *s,const uint8_t *b,size_t n){
 size_t at=0;int r;
 if(s->ended)return s->ended;
 s->last_heard=0;
 if(s->have+n>s->raw_room){size_t want=(s->have+n)*2;uint8_t *q=want>4*MOST?NULL:realloc(s->raw,want);if(!q)return fail(s,"memory",0);s->raw=q;s->raw_room=want;}
 memcpy(s->raw+s->have,b,n);s->have+=n;
 while(s->have-at>=4){
  const uint8_t *h=s->raw+at;size_t head=(h[1]&(FIRST|LAST))==FIRST?8:4,size=(size_t)h[2]<<8|h[3];
  if(s->have-at<head+size)break;
  r=frame(s,h[0],h[1],h+head,size);at+=head+size;
  if(r||s->ended)return s->ended?s->ended:r;
 }
 if(at){memmove(s->raw,s->raw+at,s->have-at);s->have-=at;}
 return 0;
}
int aa_tick(struct aa_session *s,uint64_t now){
 if(s->ended)return s->ended;
 if(!s->last_heard)s->last_heard=now?now:1;
 else if(now-s->last_heard>15000)return fail(s,"phone_silent",(int)(now-s->last_heard));
 if(!s->secure||now-s->last_ping<3000)return 0;
 s->last_ping=now;return number(s,0,0x0b,1,now*1000);
}
struct aa_session *aa_open(const struct aa_ops *o,const struct aa_settings *set){
 struct aa_session *s=calloc(1,sizeof *s);if(!s)return NULL;
 s->ops=*o;s->set=*set;s->front=1;
 if(aa_tls_load())goto no;
 s->ctx=SSL_CTX_new(TLS_client_method());
 if(!s->ctx||SSL_CTX_set_min_proto_version(s->ctx,TLS1_2_VERSION)!=1||SSL_CTX_set_max_proto_version(s->ctx,TLS1_2_VERSION)!=1)goto no;
 SSL_CTX_set_security_level(s->ctx,0);SSL_CTX_set_verify(s->ctx,SSL_VERIFY_NONE,NULL); /* the phone's certificate has no public root; the cable is the trust */
 /* the MMI's processor has no AES instructions: ChaCha20 first */
 SSL_CTX_set_cipher_list(s->ctx,"ECDHE-RSA-CHACHA20-POLY1305:ECDHE-RSA-AES128-GCM-SHA256:AES128-GCM-SHA256:DEFAULT");
 if(SSL_CTX_use_certificate_file(s->ctx,set->cert_file,SSL_FILETYPE_PEM)!=1){say(s,"certificate_file",0);goto no;}
 if(SSL_CTX_use_PrivateKey_file(s->ctx,set->key_file,SSL_FILETYPE_PEM)!=1||SSL_CTX_check_private_key(s->ctx)!=1){say(s,"certificate_key",0);goto no;}
 s->ssl=SSL_new(s->ctx);s->in=BIO_new(BIO_s_mem());s->out=BIO_new(BIO_s_mem());
 if(!s->ssl||!s->in||!s->out){BIO_free(s->in);BIO_free(s->out);goto no;}
 BIO_set_mem_eof_return(s->in,-1);BIO_set_mem_eof_return(s->out,-1);SSL_set_bio(s->ssl,s->in,s->out);SSL_set_connect_state(s->ssl);
 return s;
no:aa_close(s);return NULL;
}
int aa_begin(struct aa_session *s){uint8_t v[4]={0,1,0,1};if(navfile_on())v[3]=7; /* 1.7 brings lanes, arrival time and the older turn messages in their new form */return put(s,AA_CONTROL,0,1,v,4);}
int aa_ready(const struct aa_session *s){return s->ready&&!s->ended;}
static int input(struct aa_session *s,int field,const struct pb *e,uint64_t now){struct pb p={{0},0,0};if(!aa_ready(s))return -1;pb_int(&p,1,now*1000000);pb_sub(&p,field,e);return tell(s,AA_INPUT,0x8001,&p);}
int aa_key(struct aa_session *s,int key,int down,uint64_t now){struct pb k={{0},0,0},l={{0},0,0};pb_int(&k,1,(uint64_t)key);pb_int(&k,2,(uint64_t)!!down);pb_int(&k,3,0);pb_int(&k,4,0);pb_sub(&l,1,&k);return input(s,4,&l,now);}
int aa_turn(struct aa_session *s,int clicks,uint64_t now){struct pb k={{0},0,0},l={{0},0,0};pb_int(&k,1,65536);pb_int(&k,2,(uint64_t)(int64_t)clicks);pb_sub(&l,1,&k);return input(s,6,&l,now);}
int aa_night(struct aa_session *s,int on){s->set.night=!!on;return s->night_wanted&&!s->ended?sensor(s,10,(uint64_t)!!on):0;}
int aa_front(struct aa_session *s,int on){if(s->front==!!on)return 0;s->front=!!on;return aa_ready(s)?focus(s,1):0;}
int aa_mic_data(struct aa_session *s,const uint8_t *b,size_t n,uint64_t ts){
 uint8_t m[8+4096];int i;if(!s->running[AA_MIC]||s->ended)return 0;if(n>4096)return -1;
 for(i=0;i<8;i++)m[i]=(uint8_t)(ts>>(56-8*i));memcpy(m+8,b,n);return put(s,AA_MIC,SECRET,0,m,n+8);
}
void aa_offer_location(struct aa_session *s,int can){s->location_can=!!can;}
int aa_location(struct aa_session *s,const uint8_t *b,size_t n){return s->location_wanted&&n&&!s->ended?put(s,AA_SENSOR,SECRET,0x8003,b,n):0;}
int aa_goodbye(struct aa_session *s){return s->secure&&!s->ended?number(s,0,0x0f,1,1):0;}
void aa_close(struct aa_session *s){int i;if(!s)return;quiet(s);SSL_free(s->ssl);SSL_CTX_free(s->ctx);for(i=0;i<AA_CHANNELS;i++)free(s->join[i].b);free(s->raw);free(s);}
