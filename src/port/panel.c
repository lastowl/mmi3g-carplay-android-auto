#define _QNX_SOURCE 1
#define _POSIX_C_SOURCE 200112L
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "panel.h"
#include "gf_stream.h"
#include "quiet.h"
#include "volume.h"
/* SPDX-License-Identifier: GPL-3.0-only
 * MMI3G-Toolkit #19 comments 7105196180, 7105589337, 7107070426.
 * Foreground navigation only. No raw panel data is retained or logged. */
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
int panel_info(struct cp_plist *p){
 /* Generic Desktop multi-axis controller. Select, AC Home, AC Back,
    five constant bits, absolute X/Y, relative wheel. */
 static const unsigned char desc[]={
  5,1,9,8,161,1,21,0,37,1,117,1,149,1,5,9,9,1,129,2,
  5,12,10,35,2,10,36,2,149,2,129,2,149,5,129,3,
  5,1,9,1,161,0,21,129,37,127,117,8,149,2,9,48,9,49,129,2,192,
  149,1,9,56,129,6,192};
 int a=cp_plist_put(p,0,"hidDevices",CP_P_ARRAY,NULL,0,0);
 int d=a<0?-1:cp_plist_add(p,a,CP_P_DICT,NULL,0,0);
 if(d<0||cp_plist_put(p,d,"uuid",CP_P_STRING,KNOB_UID,sizeof KNOB_UID-1,0)<0||
 cp_plist_put(p,d,"name",CP_P_STRING,"MMI Rotary",10,0)<0||
 cp_plist_put(p,d,"displayUUID",CP_P_STRING,SCREEN_UID,sizeof SCREEN_UID-1,0)<0||
 cp_plist_put(p,d,"hidCountryCode",CP_P_UINT,NULL,0,0)<0||
 cp_plist_put(p,d,"hidProductID",CP_P_UINT,NULL,0,1)<0||
 cp_plist_put(p,d,"hidVendorID",CP_P_UINT,NULL,0,2)<0||
 cp_plist_put(p,d,"hidDescriptor",CP_P_DATA,desc,sizeof desc,0)<0)return -1;
 /* next, previous, play/pause as ordinary media keys, a controller of its own */
 {static const unsigned char keys[]={5,12,9,1,161,1,21,0,37,1,117,1,149,3,9,181,9,182,9,205,129,2,149,5,129,3,192};
 d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0);
 if(d<0||cp_plist_put(p,d,"uuid",CP_P_STRING,MEDIA_UID,sizeof MEDIA_UID-1,0)<0||
 cp_plist_put(p,d,"name",CP_P_STRING,"MMI Media Keys",14,0)<0||
 cp_plist_put(p,d,"displayUUID",CP_P_STRING,SCREEN_UID,sizeof SCREEN_UID-1,0)<0||
 cp_plist_put(p,d,"hidCountryCode",CP_P_UINT,NULL,0,0)<0||
 cp_plist_put(p,d,"hidProductID",CP_P_UINT,NULL,0,2)<0||
 cp_plist_put(p,d,"hidVendorID",CP_P_UINT,NULL,0,2)<0||
 cp_plist_put(p,d,"hidDescriptor",CP_P_DATA,keys,sizeof keys,0)<0)return -1;}
 return 0;
}
static int panel_command(unsigned seq,const char *uid,const unsigned char *report,size_t size,unsigned char *wire,size_t cap){
 struct cp_plist *p=calloc(1,sizeof *p);unsigned char body[384];size_t len;int h;
 if(!p)return -1;
 if(cp_plist_add(p,-1,CP_P_DICT,NULL,0,0)!=0||
 cp_plist_put(p,0,"type",CP_P_STRING,"hidSendReport",13,0)<0||
 cp_plist_put(p,0,"uuid",CP_P_STRING,uid,strlen(uid),0)<0||
 cp_plist_put(p,0,"hidReport",CP_P_DATA,report,size,0)<0||
 cp_plist_binary(p,body,sizeof body,&len)){free(p);return -1;}
 free(p);
 h=snprintf((char *)wire,cap,"POST /command RTSP/1.0\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: %u\r\nCSeq: %u\r\n\r\n",(unsigned)len,seq);
 if(h<1||(size_t)h+len>cap)return -1;
 memcpy(wire+h,body,len);return h+(int)len;
}
static int panel_parse(struct panel *p,const unsigned char *b,int n,unsigned *buttons,int *wheel){
 int layout;unsigned mask,menu;
 static const unsigned char prefix[]={2,3,1,0,0,0,0,0,0,0,0,17};
 if(n!=27){p->short_reads++;return 0;}
 *wheel=0;p->media=0;p->volume=0;
 if(b[0]>=1&&b[0]<=3&&!memcmp(b+1,prefix,sizeof prefix)){
  if(b[0]!=1||b[13])return 0;
  layout=2;menu=b[14];mask=b[15];
 }else if(b[14]==1&&b[15]==2){
  /* A6 C7 panel with touch pad. Format as documented by rivit98/audi-MMI-tools
     (src/common/buttons/README.md): byte 6 = main knob clockwise detents,
     byte 7 = anticlockwise, byte 1 = keys, byte 3 bit 2 = MENU. Touch pad
     messages have byte 14 = 2 and are not taken here. */
  if(b[17]!=1||b[6]>127||b[7]>127)return 0;
  /* The owner's rule: the main knob, its press (80) and BACK (40) are CarPlay's. RADIO 01, MEDIA 02,
     TEL 08, NAV 10, CAR 40 and whatever else a panel has in byte 0, MENU, and the four soft keys around the knob (byte 1: 02 04
     10 20) are Audi's: the MMI acts on them itself, so they switch to its screen (panel_switch).
     Next (01) and previous (08) go to the phone and change nothing on the screen; the volume knob
     (bytes 4, 5, press 01 in byte 2) stays Audi's, we only show the level. */
  if(p->layout&&p->layout!=3)return 0;
  p->layout=3;*wheel=(int)b[6]-(int)b[7];p->key0=(b[0]&0x7f)|(unsigned)(b[1]&0x36)<<8;p->key3=(b[3]&4)|b[0]>>7; /* MENU: 80 in byte 0 opens the main dial in the emulated A6; 04 in byte 3 also taken for it. No car record yet */
  p->media=(b[1]&1?1u:0u)|(b[1]&8?2u:0u);p->volume=b[4]||b[5]||(b[2]&1);
  *buttons=((b[1]&128)?CP_K_SELECT:0)|((b[1]&64)?CP_K_BACK:0);
  return 1;
}else{
  if(b[14]!=1||b[15]!=1||b[16]!=3||b[17]!=0||b[6]>127||b[7]>127||(b[6]&&b[7]))return 0;
  layout=1;menu=b[0];mask=b[1];*wheel=(int)b[7]-(int)b[6];
 }
 if(p->layout&&p->layout!=layout)return 0;
 p->layout=layout;
 if(menu==2){p->exit_requested=1;*buttons=0;*wheel=0;return 1;}
 /* Lower soft keys provide one focus step per press, even on panels
    with an unknown rotary format. Never repeat a held soft key. */
 if(!*wheel&&(mask&36)!=36){
  if(mask&~p->soft&4)*wheel=-1;
  if(mask&~p->soft&32)*wheel=1;
 }
 p->soft=mask&36;
 *buttons=((mask&144)?CP_K_SELECT:0)|((mask&64)?CP_K_BACK:0)|((mask&2)?CP_K_HOME:0);
 return 1;
}

/* {type: what, params: {key: value}} to the phone, as LIVI sends its commands */
static int panel_params(struct panel *p,const char *what,const char *key,const char *text,int yes,panel_tx tx,void *ctx){
 struct cp_plist *q=calloc(1,sizeof *q);unsigned char body[256];char wire[512];size_t len;int h,d;
 if(!q)return -1;
 if(cp_plist_add(q,-1,CP_P_DICT,NULL,0,0)!=0||
 cp_plist_put(q,0,"type",CP_P_STRING,what,strlen(what),0)<0||
 (d=cp_plist_put(q,0,"params",CP_P_DICT,NULL,0,0))<0||
 (text?cp_plist_put(q,d,key,CP_P_STRING,text,strlen(text),0):cp_plist_put(q,d,key,CP_P_BOOL,NULL,0,yes!=0))<0||
 cp_plist_binary(q,body,sizeof body,&len)){free(q);return -1;}
 free(q);
 h=snprintf(wire,sizeof wire,"POST /command RTSP/1.0\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: %u\r\nCSeq: %u\r\n\r\n",(unsigned)len,p->seq+1);
 if(h<1||(size_t)h+len>sizeof wire)return -1;
 memcpy(wire+h,body,len);
 if(tx(ctx,(unsigned char *)wire,(size_t)h+len)){p->txfail++;return -1;}
 p->seq++;return 0;
}
/* Ask the phone for a full picture (IDR) on the main screen. */
int panel_keyframe(struct panel *p,panel_tx tx,void *ctx){return panel_params(p,"forceKeyFrame","uuid",SCREEN_UID,0,tx,ctx);}
/* Dark or light screens and map on the phone's side. */
int panel_night(struct panel *p,int night,panel_tx tx,void *ctx){return panel_params(p,"setNightMode","nightMode",NULL,night,tx,ctx);}
int panel_siri(struct panel *p,int down,panel_tx tx,void *ctx){
 struct cp_plist *q;unsigned char body[256];char wire[512];size_t len;int h,d;
 if(p->native){if(down)p->page_voice=1;return 0;}
 q=calloc(1,sizeof *q);
 if(!q)return -1;
 if(cp_plist_add(q,-1,CP_P_DICT,NULL,0,0)!=0||
 cp_plist_put(q,0,"type",CP_P_STRING,"requestSiri",11,0)<0||
 (d=cp_plist_put(q,0,"params",CP_P_DICT,NULL,0,0))<0||
 cp_plist_put(q,d,"siriAction",CP_P_UINT,NULL,0,down?2:3)<0||
 cp_plist_binary(q,body,sizeof body,&len)){free(q);return -1;}
 free(q);
 h=snprintf(wire,sizeof wire,"POST /command RTSP/1.0\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: %u\r\nCSeq: %u\r\n\r\n",(unsigned)len,p->seq+1);
 if(h<1||(size_t)h+len>sizeof wire)return -1;
 memcpy(wire+h,body,len);
 if(tx(ctx,(unsigned char *)wire,(size_t)h+len)){p->txfail++;return -1;}
 p->seq++;return 0;
}
static int panel_emit(struct panel *p,unsigned buttons,int wheel,panel_tx tx,void *ctx){
 unsigned char report[4],wire[640];int n;
 if(p->page){
  unsigned down=buttons&~p->page_was;p->page_was=buttons;p->page_wheel+=wheel;p->page_turns+=p->layout==3?-wheel:wheel; /* the way Audi's own lists move; the phone counts the other way round */
  if(down&CP_K_SELECT)p->page_presses++;
  if(down&CP_K_BACK)p->page_backs++;
  if(!p->knob.buttons)return 0;
  buttons=0;wheel=0;
 }
 if(!tx||p->remote_off)return 0;
 if(!wheel&&buttons==p->knob.buttons)return 0;
 if((buttons&1)&&!(p->knob.buttons&1))p->clicks++;
 if((buttons&2)&&!(p->knob.buttons&2))p->homes++;
 if((buttons&4)&&!(p->knob.buttons&4))p->backs++;
 if(wheel)p->steps++;
 /* the iPhone moves one place per message, however many steps the message names (desk, 29 Dec): one message a step */
 if(wheel>10)wheel=10;
 if(wheel<-10)wheel=-10;
 do{
  int one=wheel>0?1:wheel<0?-1:0;
  if(cp_knob_report(&p->knob,p->knob.generation,buttons,one,report))return -1;
  n=panel_command(p->seq+1,KNOB_UID,report,4,wire,sizeof wire);
  if(n<0||tx(ctx,wire,(size_t)n)){p->txfail++;return -1;}
  p->seq++;wheel-=one;
 }while(wheel);
 return 0;
}
static void panel_media(struct panel *p,unsigned keys,panel_tx tx,void *ctx){
 unsigned char report=(unsigned char)keys,wire[640];int n;
 if(p->native){p->page_media|=keys&~p->media_sent;p->media_sent=keys;return;}
 if(!tx||p->remote_off||keys==p->media_sent)return;
 n=panel_command(p->seq+1,MEDIA_UID,&report,1,wire,sizeof wire);
 if(n<0||tx(ctx,wire,(size_t)n)){p->txfail++;return;}
 p->media_sent=keys;p->seq++;if(keys)p->tracks++;
}
int panel_play(struct panel *p,uint64_t now,panel_tx tx,void *ctx){
 if(!tx||p->remote_off)return -1;
 panel_media(p,4,tx,ctx);p->play_up=now+100;return p->media_sent==4?0:-1;
}
/* Audi's menus keep still only while our picture is in front and the knob is known to
   reach the phone. p->quiet stays 1 until they are proven normal again, so a failed
   restore is tried again; after one, this program never silences them any more. */
static void panel_quiet(struct panel *p,int on){
 static int use=-1;int rc;
 if(use<0){const char *e=getenv("MMI_QUIET");use=e&&*e=='1';}
 if(p->quiet==on||(on&&!use))return;
 if(on&&(p->key0||p->key3||p->held))return; /* not in the middle of a press */
 rc=mmi_menus_quiet(on);
 if(on){p->quiet=rc!=-1;if(rc)use=0;return;}
 if(rc){use=0;p->quiet_fails++;return;}
 p->quiet=0;p->quiet_fails=0;
}
/* called on every step without the right to silence them: ten tries a second; after
   3 s the session is ended, because the knob would stay dead on Audi's screens */
static void panel_normal(struct panel *p,uint64_t now){
 if(!p->quiet||now<p->quiet_at)return;
 panel_quiet(p,0);p->quiet_at=now+100;
 if(p->quiet&&p->quiet_fails>=30&&!p->quiet_stuck){p->quiet_stuck=1;fprintf(stderr,"menus_quiet=STUCK tries=%u\n",p->quiet_fails);}
}
void panel_close(struct panel *p){
 unsigned char zero[4];int i;
 for(i=0;p->quiet&&i<5;i++){
  struct timespec nap={0,10000000L};
  if(i)nanosleep(&nap,NULL);
  panel_quiet(p,0);
 }
 if(p->fd>=0)close(p->fd);
 p->fd=-1;
 if(p->knob.active)cp_knob_end(&p->knob,zero);
 p->held=0;p->soft=0;p->release_at=0;
}
/* 1: this message was a switching button. In CarPlay any of them goes to the
   MMI; on the MMI's screens MENU twice within 0.7 s comes back. */
static int panel_switch(struct panel *p,uint64_t now){
 unsigned source=p->key0&~p->was0,menu=p->key3&~p->was3;
 p->was0=p->key0;p->was3=p->key3;
 if(p->layout!=3||(!source&&!menu))return 0;
 {/* each key once: the log then tells which code each of the car's buttons really has */
  static unsigned seen0,seen3;
  if(source&~seen0||menu&~seen3){seen0|=source;seen3|=menu;printf("panel_key=%04x,%x\n",source,menu);}
 }
 if(!p->hidden){p->hidden=1;p->leave=1;p->left_by=source;p->leaves++;p->menu_at=0;return 1;}
 if(menu){
  if(p->menu_at&&now-p->menu_at<=700){p->enter=1;p->enters++;p->menu_at=0;p->let_go=now+800;}
  else p->menu_at=now?now:1;
 }else p->menu_at=0;
 return 1;
}
#ifndef PANEL_DEVICE
#define PANEL_DEVICE "/dev/ipc/ch8"
#endif
static void panel_press(struct panel *p,uint64_t now,unsigned k0,unsigned k3){
 p->layout=3;p->key0=k0;p->key3=k3;panel_switch(p,now);p->key0=p->key3=0;panel_switch(p,now);
}
/* desk test: MMI_KEYS_AT="20:menu,30:twice,50:source" presses MENU, MENU twice or
   a source button that many seconds after the first picture */
static void panel_test_keys(struct panel *p,uint64_t now){
 static struct {uint64_t at;char what;} k[8];static int count=-1;static uint64_t first;int i;
 if(count<0){
  const char *e=getenv("MMI_KEYS_AT");count=0;
  while(e&&*e&&count<8){
   char *end;unsigned long s=strtoul(e,&end,10);
   if(end==e||*end!=':')break;
   k[count].at=(uint64_t)s*1000u;k[count].what=end[1];count++;
   e=strchr(end,',');if(e)e++;
  }
 }
 if(!count)return;
 if(!first)first=now?now:1;
 for(i=0;i<count;i++)if(k[i].what&&now-first>=k[i].at){
  char w=k[i].what;k[i].what=0;
  fprintf(stderr,"test_key=%c hidden=%d\n",w,p->hidden);
  if(w=='t'){panel_press(p,now,0,4);panel_press(p,now+100,0,4);}
  else panel_press(p,now,w=='m'?0:2,w=='m'?4:0);
 }
}
/* test card only: MMI_CONTROL names a file; each one that appears holds one order:
   knob N, press, back, menu, twice, source, shot FILE */
static void panel_control(struct panel *p,uint64_t now){
 static const char *file;static int known;char b[200],*e;int fd,n;
 if(!known){known=1;file=getenv("MMI_CONTROL");if(file&&!*file)file=NULL;}
 if(!file||now<p->asked_at)return;
 p->asked_at=now+100;
 fd=open(file,O_RDONLY);if(fd<0)return;
 n=read(fd,b,sizeof b-1);close(fd);unlink(file);
 if(n<=0)return;
 b[n]=0;if((e=strchr(b,'\n')))*e=0;
 if(!strncmp(b,"shot ",5)){fprintf(stderr,"test_shot=%d\n",mmi_gf_stream_shot(b+5));return;}
 fprintf(stderr,"test_order=%.20s hidden=%d\n",b,p->hidden);
 if(!strcmp(b,"menu"))panel_press(p,now,0,4);
 else if(!strcmp(b,"soft"))panel_press(p,now,0x200,0);
 else if(!strcmp(b,"next"))p->ask='n';
 else if(!strcmp(b,"volume"))p->volume_until=now+4000;
 else if(!strcmp(b,"radio"))panel_press(p,now,1,0);
 else if(!strcmp(b,"source"))panel_press(p,now,2,0);
 else if(!strcmp(b,"twice")){panel_press(p,now,0,4);panel_press(p,now+100,0,4);}
 else if(!p->hidden){
  if(!strncmp(b,"knob ",5)){p->ask_n=atoi(b+5);if(p->ask_n>=-10&&p->ask_n<=10&&p->ask_n)p->ask='k';}
  else if(!strcmp(b,"press"))p->ask='p';
  else if(!strcmp(b,"back"))p->ask='b';
 }
}
/* MMI_REQUEST names the empty file that a press on the row in Audi's source list makes.
   The card's script reads it only while no session runs, so here it is ours: removing
   it is taking it. It is one wish to see CarPlay now, never a toggle or a later one. */
static void panel_request(struct panel *p,uint64_t now){
 static const char *file;static int known;int use;
 if(!known){known=1;file=getenv("MMI_REQUEST");if(file&&!*file)file=NULL;}
 if(!file||now<p->asked_row)return;
 p->asked_row=now+200;
 if(unlink(file))return;
 p->requests++;use=p->hidden&&!p->leave&&!p->enter&&!p->exit_requested;
 fprintf(stderr,"menu_row=%s n=%u\n",use?"open":"ignored",p->requests);
 if(use){p->enter=1;p->menu_at=0;p->let_go=now+800;}
}
/* The entry in Audi's menus (menu/src/smartphone/Entry.java) and we talk through empty or one-line files:
   front = CarPlay came to the front; other = another source was chosen, in the menus or on the dash. With
   CarPlay in front the knob does not reach the menus, so then it was the dash, or Audi's own doing. */
#define FILE_FRONT "/dev/shmem/smartphone-front"
#define FILE_OTHER "/dev/shmem/smartphone-other"
/* showing = CarPlay is in front now: only then the wheel's speech button comes to us (file siri) and not to Audi */
#define FILE_SHOWING "/dev/shmem/smartphone-showing"
#define FILE_SIRI "/dev/shmem/smartphone-siri"
void panel_chosen(void){int fd=getenv("MMI_REQUEST")?open("/dev/shmem/smartphone-left",O_WRONLY|O_CREAT,0666):-1;if(fd>=0)close(fd);}
void panel_gone(void){unlink(FILE_SHOWING);unlink(FILE_SIRI);}
static void panel_speech(struct panel *p,uint64_t now,panel_tx tx,void *ctx){
 int show=p->front_at&&!p->hidden&&!p->exit_requested&&tx!=NULL&&getenv("MMI_REQUEST"),fd;
 if(show!=p->shown){
  p->shown=show;
  if(show){unlink(FILE_SIRI);fd=open(FILE_SHOWING,O_WRONLY|O_CREAT|O_TRUNC,0666);if(fd>=0)close(fd);}else panel_gone();
 }
 if(!show||now<p->asked_siri)return;
 p->asked_siri=now+100;
 if(unlink(FILE_SIRI))return;
 {int a=panel_siri(p,1,tx,ctx),b=panel_siri(p,0,tx,ctx);fprintf(stderr,"wheel_speech=%u rc=%d,%d\n",++p->siri,a,b);}
}
void panel_front(struct panel *p,uint64_t now){
 int fd;unlink(FILE_OTHER);p->front_at=now;
 if(!getenv("MMI_REQUEST"))return;
 fd=open(FILE_FRONT,O_WRONLY|O_CREAT|O_TRUNC,0666);if(fd>=0)close(fd);
}
static void panel_other(struct panel *p,uint64_t now){
 char b[40];int fd,n,use;
 if(now<p->asked_other)return;
 p->asked_other=now+200;
 fd=open(FILE_OTHER,O_RDONLY);if(fd<0)return;
 n=read(fd,b,sizeof b-1);close(fd);
 if(n<=0)return; /* being written */
 unlink(FILE_OTHER);b[n]=0;b[strcspn(b,"\r\n")]=0;
 /* right after coming to the front Audi's player is still settling: "source" lines then are not a person's */
 /* before CarPlay was in front at all, it is what the MMI chose while starting (rz2: "source radio") */
 use=p->front_at&&!p->hidden&&!p->leave&&!p->enter&&!p->exit_requested&&(strncmp(b,"source",6)||now-p->front_at>=10000);
 fprintf(stderr,"other_source=%s used=%d after_ms=%lu\n",b,use,(unsigned long)(now-p->front_at));
 if(use){p->hidden=1;p->leave=1;p->left_by=2;p->leaves++;p->menu_at=0;}
}
/* The MMI is on screen: only look for the way back. dev-ipc gives each reader
   its own copy of a message and a reader that stops reading holds up the MMI's
   own reader after 32 messages (rivit98/audi-MMI-tools, buttons/README.md), so
   this keeps reading. */
static void panel_behind(struct panel *p,uint64_t now,int (*owner)(void)){
 unsigned i,keys;int wheel,n;unsigned char b[28];
 p->due=now+50;
 if(owner&&now-p->looked>=500){
  /* our picture is in front again without a button (after the reversing camera, say) */
  p->looked=now;if(owner()){p->enter=1;return;}
 }
 if(p->fd<0){p->fd=open("/dev/ipc/ch8",O_RDONLY|O_NONBLOCK);if(p->fd<0)return;}
 for(i=0;i<32;i++){
  n=read(p->fd,b,sizeof b);
  if(n<0&&(errno==EAGAIN||errno==EINTR||errno==EWOULDBLOCK))break;
  if(n<=0){close(p->fd);p->fd=-1;break;}
  if(panel_parse(p,b,n,&keys,&wheel))panel_switch(p,now);
 }
}
int mmi_panel_watch(const char *file){
 struct panel p;struct timespec t,nap={0,50000000L};uint64_t now;int fd;
 if(!file||!*file)return 2;
 memset(&p,0,sizeof p);p.fd=-1;p.hidden=1;
 for(;;){
  if(clock_gettime(CLOCK_MONOTONIC,&t))return 1;
  now=(uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;
  panel_behind(&p,now,NULL);
  if(p.enter){
   p.enter=0;fd=open(file,O_WRONLY|O_CREAT,0600);if(fd>=0)close(fd);
   fprintf(stderr,"menu_twice=%u\n",p.enters);
  }
  if(p.fd<0){struct timespec longer={1,0};nanosleep(&longer,NULL);}
  else nanosleep(&nap,NULL);
 }
}
void panel_step(struct panel *p,uint64_t now,int (*owner)(void),panel_tx tx,void *ctx){
 unsigned i,keys;int wheel,n;unsigned char b[28];
 if(p->quiet){mmi_menus_beat((unsigned)now);if(p->disabled||p->exit_requested||p->hidden||!tx||p->remote_off)panel_normal(p,now);}
 panel_request(p,now);panel_other(p,now);panel_speech(p,now,tx,ctx);
 if(p->play_up&&now>=p->play_up){p->play_up=0;panel_media(p,0,tx,ctx);}
 if(p->disabled||p->exit_requested||now<p->due)return;
 p->due=now+25;
 panel_test_keys(p,now);
 panel_control(p,now);
 if(p->hidden){p->owner_at=0;
  if(p->knob.active){if(panel_emit(p,0,0,tx,ctx))p->remote_off=1;panel_close(p);}
  if(!p->leave&&!p->enter)panel_behind(p,now,owner);
  return;
 }
 /* asking the layer manager reads its whole state: ten times a second is enough */
 if(!p->owner_at||now>=p->owner_at){p->owner_was=owner();p->owner_at=now+100;}
 if(!p->owner_was){p->owner_at=0;
  if(p->knob.active&&panel_emit(p,0,0,tx,ctx))p->disabled=1;
  panel_close(p);p->due=now+250;
  /* the MMI put its own screen in front without one of our buttons: the same
     as leaving, so that MENU twice brings CarPlay back */
  if(++p->lost>=4){p->lost=0;p->hidden=1;p->leave=1;p->left_by=0;p->leaves++;p->menu_at=0;p->looked=now;}
  return;
 }
 p->lost=0;
 if(p->fd<0){
  p->fd=open(PANEL_DEVICE,O_RDONLY|O_NONBLOCK);
  if(p->fd<0&&(errno==EAGAIN||errno==EINTR||errno==EBUSY)){p->due=now+500;return;}
  if(p->fd<0){fprintf(stderr,"panel_unavailable=%d\n",errno);p->disabled=1;return;}
  if(cp_knob_begin(&p->knob,1))goto stop;
  puts("panel=foreground");mmi_volume_begin();
 }
 /* A full press and release can arrive in one read cycle. Keep Select
    visible across service ticks without sleeping in the video loop. */
 if(p->release_at&&p->held==0&&now>=p->release_at){
  p->release_at=0;
  if(panel_emit(p,0,0,tx,ctx))p->remote_off=1;
 }
 /* one of our own messages must have gone out first, so the first click after the start
    still moves both; and the car's own panel must have been recognised */
 if(tx&&!p->remote_off&&p->layout==3&&p->seq){mmi_menus_beat((unsigned)now);panel_quiet(p,1);}
 if(p->ask){
  char a=p->ask;p->ask=0;
  if(a=='n'){panel_media(p,1,tx,ctx);panel_media(p,0,tx,ctx);}
  else if(tx&&!p->remote_off){
   if(a!='k')p->release_at=now+70;
   if(panel_emit(p,a=='p'?CP_K_SELECT:a=='b'?CP_K_BACK:0,a=='k'?p->ask_n:0,tx,ctx))p->remote_off=1;
   else mmi_gf_stream_pressed();
  }
 }
 for(i=0;i<8;i++){
  n=read(p->fd,b,sizeof b);
  if(n<0&&(errno==EAGAIN||errno==EINTR||errno==EWOULDBLOCK))break;
  if(!n)break;
  if(n<0){ /* once in the car (29 Dec) this switched the knob off for the rest of the session: open it again */
   fprintf(stderr,"panel_read_error=%d n=%u\n",errno,p->reopened+1);
   if(++p->reopened>20)goto stop;
   if(p->knob.active&&p->knob.buttons&&panel_emit(p,0,0,tx,ctx))p->remote_off=1;
   panel_close(p);p->release_at=p->held=0;p->due=now+250;return;
  }
  if(!panel_parse(p,b,n,&keys,&wheel)){p->ignored++;if(n==27)p->unknown++;continue;}
  if(!p->accepted++)fprintf(stderr,"panel_layout=%d\n",p->layout);
  if(p->volume)p->volume_until=now+2000;
  if(panel_switch(p,now)){if(p->media_sent)panel_media(p,0,tx,ctx);p->looked=now;panel_normal(p,now);return;}
  if(p->exit_requested){
   panel_close(p);puts("panel_exit=media");return;
  }
  /* the press that chose CarPlay on Audi's screen is not one for CarPlay */
  if(p->let_go){if(keys&&now<p->let_go)continue;p->let_go=0;}
  if(!tx||p->remote_off)continue;
  panel_media(p,p->media,tx,ctx);
  if(!keys&&!wheel&&p->knob.buttons==CP_K_SELECT&&p->release_at>now){p->held=0;continue;}
  if(p->release_at&&(keys!=CP_K_SELECT||wheel||!p->held)){
   p->release_at=0;
   if(panel_emit(p,0,0,tx,ctx)){p->remote_off=1;continue;}
  }
  if(keys==CP_K_SELECT&&p->knob.buttons!=CP_K_SELECT)p->release_at=now+70;
  if(panel_emit(p,keys,wheel,tx,ctx)){p->remote_off=1;continue;}
  if(keys||wheel)mmi_gf_stream_pressed();
  p->held=keys?now+1200:0;
 }
  /* the level follows the knob a moment later: ask while the bar is up */
 if(p->volume_until&&now>=p->volume_at){
  p->volume_at=now+80;
  if(now>=p->volume_until)p->volume_until=0;
  else{int v=mmi_volume_level();if(v>=0)mmi_gf_stream_volume(v);}
 }
 if(p->held&&now>=p->held){if(panel_emit(p,0,0,tx,ctx))p->remote_off=1;p->held=0;p->release_at=0;}
 return;
stop:
 if(p->knob.active&&p->knob.buttons)panel_emit(p,0,0,tx,ctx);
 panel_close(p);p->disabled=1;puts("panel=stopped");
}
