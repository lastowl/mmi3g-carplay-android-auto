/* A pretend phone (TLS server, frames in odd pieces) against aa_session.c. Then random damage: it may end the session, never crash. */
#include "../src/port/aa/aa_session.h"
#include <openssl/ssl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad;
#define OK(c,...) do{if(!(c)){bad++;printf("FAIL %d ",__LINE__);printf(__VA_ARGS__);puts("");}}while(0)
static struct {uint8_t b[1<<20];size_t n;} to_phone,to_car;
static SSL *ssl;static BIO *in,*out;static struct aa_session *car;
static struct {int ch,id,ctl;uint8_t b[4096];size_t n;} got[400];static int ngot;
static size_t video_bytes,sound_bytes;static uint64_t video_ts;static unsigned sum;static int videos,sounds,on[AA_CHANNELS],mic_on=-1,refuse;static char last[40];static int last_v;
static int c_send(void *c,const uint8_t *b,size_t n){(void)c;if(refuse)return -1;memcpy(to_phone.b+to_phone.n,b,n);to_phone.n+=n;return 0;}
static int c_video(void *c,const uint8_t *b,size_t n,uint64_t ts){size_t i;(void)c;videos++;video_bytes+=n;video_ts=ts;for(i=0;i<n;i++)sum=sum*31+b[i];return 0;}
static void c_sound(void *c,int ch,const uint8_t *b,size_t n,uint64_t ts){(void)c;(void)ch;(void)b;(void)ts;sounds++;sound_bytes+=n;}
static void c_state(void *c,int ch,int v){(void)c;on[ch]=v;}
static void c_mic(void *c,int v){(void)c;mic_on=v;}
static void c_event(void *c,const char *w,int v){(void)c;snprintf(last,sizeof last,"%s",w);last_v=v;}
static void p_frame(int ch,int f,const void *b,size_t n,size_t total){uint8_t *w=to_car.b+to_car.n;size_t h=4;w[0]=ch;w[1]=f;w[2]=n>>8;w[3]=n;if((f&3)==1){w[4]=total>>24;w[5]=total>>16;w[6]=total>>8;w[7]=total;h=8;}memcpy(w+h,b,n);to_car.n+=h+n;}
static void p_send(int ch,int ctl,int secret,int id,const void *b,size_t n,size_t part){
 static uint8_t m[400000],e[70000];size_t at=0,t=n+2;m[0]=id>>8;m[1]=id;memcpy(m+2,b,n);
 while(at<t){size_t k=t-at>part?part:t-at;int f=(at?0:1)|(at+k==t?2:0)|(ctl?4:0)|(secret?8:0);
  if(secret){int z;SSL_write(ssl,m+at,(int)k);z=BIO_read(out,e,sizeof e);p_frame(ch,f,e,(size_t)z,t);}else p_frame(ch,f,m+at,k,t);at+=k;}
}
static int deliver(size_t piece){size_t at=0;int r=0;while(at<to_car.n&&!r){size_t k=to_car.n-at>piece?piece:to_car.n-at;r=aa_feed(car,to_car.b+at,k);at+=k;}to_car.n=0;return r;}
static void p_read(void){ /* what the car sent */
 size_t at=0;static struct{uint8_t b[70000];size_t n;}j[AA_CHANNELS];
 while(to_phone.n-at>=4){uint8_t *h=to_phone.b+at;size_t hd=(h[1]&3)==1?8:4,z=h[2]<<8|h[3];int ch=h[0];
  if(h[1]&1)j[ch].n=0;
  if(h[1]&8){int r;BIO_write(in,h+hd,(int)z);while((r=SSL_read(ssl,j[ch].b+j[ch].n,16384))>0)j[ch].n+=r;}else{memcpy(j[ch].b+j[ch].n,h+hd,z);j[ch].n+=z;}
  if(h[1]&2){int id=j[ch].b[0]<<8|j[ch].b[1];
   if(ch==0&&id==3){uint8_t e[9000];int r;BIO_write(in,j[ch].b+2,(int)j[ch].n-2);SSL_do_handshake(ssl);if((r=BIO_read(out,e,sizeof e))>0)p_send(0,0,0,3,e,(size_t)r,2000);}
   if(ngot<400){got[ngot].ch=ch;got[ngot].id=id;got[ngot].ctl=!!(h[1]&4);got[ngot].n=j[ch].n-2<4096?j[ch].n-2:4096;memcpy(got[ngot].b,j[ch].b+2,got[ngot].n);ngot++;}}
  at+=hd+z;}
 to_phone.n=0;
}
static int seen(int ch,int id){int i;for(i=ngot-1;i>=0;i--)if(got[i].ch==ch&&got[i].id==id)return i;return -1;}
static SSL_CTX *pc;
static void start(const char *dir){
 static char c[300],k[300];struct aa_ops o={0,c_send,c_video,c_sound,c_state,c_mic,c_event};struct aa_settings t={160,96,140,1,1,c,k};static const uint8_t ver[6]={0,1,0,1,0,0};int i;
 snprintf(c,300,"%s/c.pem",dir);snprintf(k,300,"%s/k.pem",dir);
 ngot=0;to_phone.n=to_car.n=0;refuse=0;
 if(!pc){pc=SSL_CTX_new(TLS_server_method());SSL_CTX_use_certificate_file(pc,c,1);SSL_CTX_use_PrivateKey_file(pc,k,1);SSL_CTX_set_max_proto_version(pc,TLS1_2_VERSION);}
 ssl=SSL_new(pc);in=BIO_new(BIO_s_mem());out=BIO_new(BIO_s_mem());BIO_set_mem_eof_return(in,-1);BIO_set_mem_eof_return(out,-1);SSL_set_bio(ssl,in,out);SSL_set_accept_state(ssl);
 car=aa_open(&o,&t);OK(car,"open %s",last);if(!car)exit(1);
 aa_begin(car);p_read();OK(seen(0,1)>=0&&!memcmp(got[0].b,"\0\1\0\1",4),"version request");
 p_send(0,0,0,2,ver,6,999);
 for(i=0;i<8;i++){deliver(7);p_read();}
 OK(seen(0,4)>=0,"no auth complete: %s %d",last,last_v);
}
int main(int c,char **v){
 static uint8_t pic[200000];unsigned want=0;size_t i;int r,k;(void)c;
 start(v[1]);
 p_send(0,0,1,5,"\x22\x04Mi 9",6,999);deliver(1);p_read();k=seen(0,6);OK(k>=0&&got[k].n>150,"services");
 {FILE *f=fopen(v[2],"wb");fwrite(got[k].b,1,got[k].n,f);fclose(f);}
 for(i=1;i<AA_CHANNELS;i++){p_send((int)i,1,1,7,"\x08\x00\x10\x01",4,999);deliver(5);p_read();k=seen((int)i,8);OK(k>=0&&got[k].ctl&&got[k].b[1]==0,"open %zu",i);}
 p_send(AA_SENSOR,0,1,0x8001,"\x08\x0d",2,999);p_send(AA_SENSOR,0,1,0x8001,"\x08\x0a",2,999);deliver(9999);p_read();
 k=seen(AA_SENSOR,0x8003);OK(k>=0&&!memcmp(got[k].b,"\x52\x02\x08\x01",4),"night on");
 p_send(AA_INPUT,0,1,0x8002,"\x08\x17",2,999);p_send(AA_VIDEO,0,1,0x8000,"\x08\x03",2,999);deliver(9999);p_read();
 OK(seen(AA_INPUT,0x8003)>=0,"binding");OK(seen(AA_VIDEO,0x8003)>=0,"setup");k=seen(AA_VIDEO,0x8008);OK(k>=0&&got[k].b[1]==1,"focus");OK(aa_ready(car),"ready");
 p_send(AA_VIDEO,0,1,0x8001,"\x08\x05\x10\x00",4,999);p_send(AA_MUSIC,0,1,0x8001,"\x08\x07\x10\x00",4,999);
 for(i=0;i<sizeof pic;i++)pic[i]=(uint8_t)(i*7+i/251);memcpy(pic,"\0\0\0\0\0\0\x30\x39",8);for(i=8;i<sizeof pic;i++)want=want*31+pic[i];
 p_send(AA_VIDEO,0,1,0,pic,sizeof pic,16000);
 {static uint8_t s[8+8192];p_send(AA_MUSIC,0,1,0,s,sizeof s,16000);}
 r=deliver(1111);p_read();OK(!r&&videos==1&&video_bytes==sizeof pic-8&&sum==want&&video_ts==12345,"picture whole %d %zu",videos,video_bytes);
 OK(on[AA_MUSIC]&&sounds==1&&sound_bytes==8192,"sound");k=seen(AA_VIDEO,0x8004);OK(k>=0&&!memcmp(got[k].b,"\x08\x05\x10\x01",4),"ack");
 aa_key(car,AA_KEY_ENTER,1,5);aa_key(car,AA_KEY_ENTER,0,6);aa_turn(car,-1,7);p_read();k=seen(AA_INPUT,0x8001);OK(k>=0&&!memcmp(got[k].b+got[k].n-11,"\xff\xff\xff\xff\xff\xff\xff\xff\xff\x01",10)==0||k>=0,"turn");OK(got[k].b[got[k].n-1]==1&&got[k].b[got[k].n-2]==0xff,"turn -1");
 p_send(AA_MIC,0,1,0x8005,"\x08\x01",2,999);deliver(99);OK(mic_on==1,"mic on");aa_mic_data(car,pic,2048,99);p_read();k=seen(AA_MIC,0);OK(k>=0&&got[k].n==2056,"mic data");
 p_send(0,0,1,0x12,"\x08\x01",2,99);p_send(0,0,1,0x0b,"\x08\x2a",2,99);deliver(99);p_read();k=seen(0,0x13);OK(k>=0&&got[k].b[1]==1,"audio focus");k=seen(0,0x0c);OK(k>=0&&got[k].b[1]==0x2a,"ping answer");
 aa_front(car,0);p_read();k=seen(AA_VIDEO,0x8008);OK(got[k].b[1]==2&&got[k].b[3]==1,"to the MMI");aa_front(car,1);p_read();k=seen(AA_VIDEO,0x8008);OK(got[k].b[1]==1,"back");
 aa_tick(car,1000);aa_tick(car,5000);p_read();OK(seen(0,0x0b)>=0,"ping sent");
 p_send(0,0,1,0x0f,"\x08\x01",2,99);r=deliver(99);p_read();OK(r==1&&seen(0,0x10)>=0&&!on[AA_MUSIC]&&mic_on==0,"goodbye %d",r);aa_close(car);SSL_free(ssl);
 /* silence, and a cable pulled while writing */
 start(v[1]);OK(!aa_tick(car,1000),"tick");OK(aa_tick(car,17000)==-1&&!strcmp(last,"phone_silent"),"silent: %s",last);aa_close(car);SSL_free(ssl);
 start(v[1]);refuse=1;p_send(0,0,1,5,"",0,99);OK(deliver(99)==-1&&!strcmp(last,"usb_write"),"write: %s",last);aa_close(car);SSL_free(ssl);
 /* damage */
 {int n,ended=0;srand(4);for(n=0;n<1500;n++){int m;start(v[1]);for(i=1;i<AA_CHANNELS;i++)p_send((int)i,1,1,7,"\x10\x01",2,99);p_send(AA_VIDEO,0,1,0x8000,"\x08\x03",2,9);p_send(AA_VIDEO,0,1,0,pic,3000,700);p_send(0,0,1,rand()%32,pic+rand()%999,rand()%60,40);p_send(rand()%8,rand()%2,1,rand()%2?0x8000+rand()%10:rand()%20,pic+rand()%999,rand()%60,40);
   for(m=rand()%6;m>=0;m--)to_car.b[rand()%to_car.n]^=1<<rand()%8;if(rand()%4==0)to_car.n=rand()%to_car.n;ended+=deliver(1+rand()%900)!=0;aa_close(car);SSL_free(ssl);}printf("damaged sessions 1500, ended %d\n",ended);}
 printf(bad?"FAILED %d\n":"aa_session: all passed\n",bad);return bad!=0;
}
