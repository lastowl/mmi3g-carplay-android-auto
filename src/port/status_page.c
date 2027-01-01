/* SPDX-License-Identifier: GPL-3.0-only */
#include "status_page.h"
#include "status_font.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define W 800
#define H 480
#define STEPS 7
static const struct {const char *stage;int step;} map[]={
 {"air_bluetooth",0},{"air_wifi",1},{"air_called",2},
 {"usb_driver",0},{"phone_activate",0},{"usb_mode",1},{"usb_configuration",1},
 {"accessory_identity",2},{"phone_pair_record",2},{"native_crypto",2},{"native_entropy",2},
 {"usbmux_open",2},{"phone_pair_generate",2},{"phone_pair_check",2},
 {"carkit_tls",3},{"carkit_link",3},{"ncm_open",4},{"ipv6_interface",4},{"ipv6_neighbor",4},
 {"android_find",0},{"android_switch",1},{"android_open",2},{"android_services",3},{"android_video",4},
 {"iap2_authentication",5},{"display_prepare",6},{"control_listener",6},{"video_session",6},{"initial_setup",6}};
static const char *const names[STEPS]={"iPhone found on the USB cable","iPhone switched to CarPlay mode","Trust between the car and the iPhone",
 "Secure link","Network over the cable","Apple certificate check","Start CarPlay"};
static const char *const hints[STEPS]={"","","If the iPhone asks, unlock it and tap Trust. The first time can take a minute.","","","","Waiting for the first picture"};
static const char *const names_a[]={"Android phone found on the USB cable","Phone switched to Android Auto","Phone answered","Secure link","Start Android Auto"};
static const char *const hints_a[]={"","If the phone asks, unlock it and allow Android Auto.","Unlock the phone. The first time it asks some questions: answer them on the phone.","","Waiting for the first picture"};
static const char *const names_w[]={"Connect to the iPhone by Bluetooth","iPhone joins the car's Wi-Fi","Start CarPlay"};
static const char *const hints_w[]={"Keep Bluetooth on and the iPhone unlocked.","If the iPhone asks, unlock it and allow CarPlay.","Waiting for the first picture"};
static const char *const names_wa[]={"Connect to the phone by Bluetooth","Phone joins the car's Wi-Fi","Phone answered","Secure link","Start Android Auto"};
static const char *const hints_wa[]={"Keep Bluetooth on and the phone unlocked.","If the phone asks, unlock it and allow Android Auto.","Unlock the phone. The first time it asks some questions: answer them on the phone.","","Waiting for the first picture"};
static int android,wireless;
#define COUNT (android?5:wireless?3:STEPS)
#define NAME(i) (wireless&&android?names_wa[i]:wireless?names_w[i]:android?names_a[i]:names[i])
#define HINT(i) (wireless&&android?hints_wa[i]:wireless?hints_w[i]:android?hints_a[i]:hints[i])
void mmi_status_android(void){android=1;}
void mmi_status_wireless(void){wireless=1;}
static const char *const legal[2]={"CarPlay is a trademark of Apple Inc. Android Auto is a trademark of Google LLC.",
 "This project is not affiliated with or endorsed by either."};
static struct {
 struct mmi_video_output real;
 int attached,opened,video,dead,step,drawn_step,page;
 unsigned char *buf;char stage[40];
 struct timespec first,last;
} s;
static unsigned long ms_since(const struct timespec *t){
 struct timespec n;
 if(clock_gettime(CLOCK_MONOTONIC,&n))return 0;
 return (unsigned long)((n.tv_sec-t->tv_sec)*1000L+(n.tv_nsec-t->tv_nsec)/1000000L);
}
static int width(const struct status_font *f,const char *t){
 int w=0;for(;*t;t++){unsigned c=(unsigned char)*t;if(c<32||c>126)c='?';w+=f->g[c-32].w;}return w;
}
/* grey text on the luma plane; level is the brightness of the letters */
static int text(unsigned char *y,int x,int top,const struct status_font *f,const char *t,int level){
 for(;*t;t++){
  unsigned c=(unsigned char)*t;const struct status_glyph *g;const unsigned char *p;int gx,gy,n=0;
  if(c<32||c>126)c='?';
  g=&f->g[c-32];p=f->px+g->at;
  for(gy=0;gy<f->h;gy++)for(gx=0;gx<g->w;gx++,n++){
   int a=(n&1)?(p[n>>1]&15):(p[n>>1]>>4),px=x+gx,py=top+gy;
   if(a&&px>=0&&px<W&&py>=0&&py<H){unsigned char *d=y+py*W+px;*d=(unsigned char)(*d+((level-*d)*a)/15);}
  }
  x+=g->w;
 }
 return x;
}
static void box(unsigned char *b,int x,int y,int w,int h,int luma,int u,int v){
 int i,j;
 for(j=y;j<y+h&&j<H;j++)for(i=x;i<x+w&&i<W;i++){
  b[j*W+i]=(unsigned char)luma;
  b[W*H+(j/2)*(W/2)+i/2]=(unsigned char)u;b[W*H+W*H/4+(j/2)*(W/2)+i/2]=(unsigned char)v;
 }
}
/* up to `most` short lines of plain text from a file written by the start script */
static int lines(const char *file,char out[][72],int most){
 FILE *f;int n=0;
 if(!file||!*file||!(f=fopen(file,"r")))return 0;
 while(n<most&&fgets(out[n],72,f)){
  char *p=out[n];size_t k=strcspn(p,"\r\n");
  if(!p[k]&&k==71){int ch;while((ch=fgetc(f))!=EOF&&ch!='\n'){}}
  p[k]=0;for(;*p;p++)if((unsigned char)*p<32||(unsigned char)*p>126)*p='?';
  if(out[n][0])n++;
 }
 fclose(f);return n;
}
void mmi_status_render(unsigned char *b,int step,int failed,const char *stage,unsigned seconds,const char *file,int notice,int rc){
 char extra[8][72],line[120];int i,n,y;
 memset(b,22,W*H);memset(b+W*H,128,W*H/2);
 box(b,0,0,W,58,44,128,128);
 text(b,24,8,&font_big,"CarPlay / Android Auto",235);
 {const char *v=getenv("MMI_VERSION");
  if(v&&*v){snprintf(line,sizeof line,"Version %.24s",v);text(b,W-24-width(&font_small,line),20,&font_small,line,170);}}
 y=70;
 n=lines(file,extra,notice?8:3);
 for(i=0;i<n;i++){text(b,24,y,&font_text,extra[i],notice?225:170);y+=notice?36:31;}
 if(!notice){
  y=170;
  for(i=0;i<COUNT;i++){
   int done=i<step,now=i==step,bad=now&&failed;
   /* a small coloured mark: green done, amber now, red stopped, grey to come */
   if(done)box(b,28,y+9,14,14,150,44,21);
   else if(bad)box(b,28,y+9,14,14,81,90,240);
   else if(now)box(b,28,y+9,14,14,170,40,170);
   else box(b,28,y+9,14,14,60,128,128);
   text(b,56,y,&font_text,NAME(i),done?170:now?235:95);
   y+=32;
  }
  y=170+COUNT*32+6;
  if(failed)snprintf(line,sizeof line,wireless?"Stopped at this step (%s, code %d). Keep the phone near, with Bluetooth on.":"Stopped at this step (%s, code %d). Unplug the phone and try again.",stage&&*stage?stage:"?",rc);
  else if(step>=0&&step<COUNT&&HINT(step)[0])snprintf(line,sizeof line,"%s",HINT(step));
  else line[0]=0;
  if(line[0])text(b,24,y,&font_small,line,failed?235:190);
  snprintf(line,sizeof line,"%s  %u s",stage&&*stage?stage:"",seconds);
  text(b,W-24-width(&font_small,line),64,&font_small,line,110);
 }
 for(i=0;i<2;i++)text(b,(W-width(&font_small,legal[i]))/2,H-46+i*20,&font_small,legal[i],120);
}
void mmi_page_text(unsigned char *b,int x,int y,int size,const char *t,int level){text(b,x,y,size?&font_text:&font_small,t,level);}
int mmi_page_width(int size,const char *t){return width(size?&font_text:&font_small,t);}
void mmi_page_box(unsigned char *b,int x,int y,int w,int h,int luma,int u,int v){box(b,x,y,w,h,luma,u,v);}
void mmi_page_begin(unsigned char *b,const char *title){
 int i;memset(b,22,W*H);memset(b+W*H,128,W*H/2);box(b,0,0,W,58,44,128,128);text(b,24,8,&font_big,title,235);
 for(i=0;i<2;i++)text(b,(W-width(&font_small,legal[i]))/2,H-46+i*20,&font_small,legal[i],120);
}
/* the volume over CarPlay: a small picture of its own, 32 bits a pixel; level of 60 as on the MMI's own bar */
void mmi_status_volume(unsigned *px,int w,int h,int level){
 static const struct status_font *const f=&font_small;char t[8];const char *q;int x,y,i,j,n,full=level>60?60:level<0?0:level;
 for(y=0;y<h;y++)for(x=0;x<w;x++){int edge=x<2||y<2||x>=w-2||y>=h-2;px[y*w+x]=edge?0x707070u:0x1c1c1eu;}
 for(x=0;x<26;x++)for(y=0;y<=x/2;y++)px[(h/2+7-y)*w+18+x]=0xf0f0f0u;           /* the wedge */
 for(y=h/2-6;y<h/2+7;y++)for(x=56;x<w-62;x++){int in=x<56+(w-118)*full/60;px[y*w+x]=in?0xffffffu:0x48484au;}
 snprintf(t,sizeof t,"%d",level);x=w-50;
 for(q=t;*q;q++){const struct status_glyph *g=&f->g[(unsigned char)*q-32];const unsigned char *p=f->px+g->at;
  for(n=0,j=0;j<f->h;j++)for(i=0;i<g->w;i++,n++){int a=(n&1)?(p[n>>1]&15):(p[n>>1]>>4),py=h/2-f->h/2+j,v;
   if(a&&py>=0&&py<h&&x+i<w){v=28+(255-28)*a/15;px[py*w+x+i]=(unsigned)(v<<16|v<<8|v);}}
  x+=g->w;}
}
static void shut(void){
 if(s.opened){s.real.close(s.real.context);s.opened=0;}
}
static int show(void){
 struct cp_h264_picture pic;
 if(!s.attached||s.video||s.dead)return -1;
 if(!s.buf&&!(s.buf=malloc(W*H*3/2))){s.dead=1;return -1;}
 if(!s.opened){
  if(s.real.open(s.real.context,W,H)){s.real.close(s.real.context);s.dead=1;puts("status_page=unavailable");return -1;}
  s.opened=1;puts("status_page=shown");
 }
 memset(&pic,0,sizeof pic);pic.i420=s.buf;pic.width=pic.visible_width=W;pic.height=pic.visible_height=H;
 if(s.real.picture(s.real.context,&pic)){shut();s.dead=1;puts("status_page=lost");return -1;}
 clock_gettime(CLOCK_MONOTONIC,&s.last);
 return 0;
}
static int w_open(void *c,unsigned w,unsigned h){
 int rc;(void)c;
 s.video=1;
 if(s.opened){
  (void)w;(void)h;return 0; /* the display takes any of our picture sizes once open */
 }
 rc=s.real.open(s.real.context,w,h);if(rc==2){s.video=0;return rc;} /* Audi uses the screen: nothing is open yet */
 s.opened=1;
 return rc;
}
static int w_picture(void *c,const struct cp_h264_picture *p){(void)c;s.video=1;if(s.page)return 0; /* decoded, so the phone's stream stays whole, but not shown */ return s.real.picture(s.real.context,p);}
static void w_close(void *c){(void)c;shut();}
int mmi_page_show(unsigned char *b){
 struct cp_h264_picture pic;
 if(!s.attached)return -1;
 if(!s.opened){if(s.real.open(s.real.context,W,H)){s.real.close(s.real.context);return -1;}s.opened=1;}
 memset(&pic,0,sizeof pic);pic.i420=b;pic.width=pic.visible_width=W;pic.height=pic.visible_height=H;
 s.page=1;return s.real.picture(s.real.context,&pic);
}
void mmi_page_end(void){s.page=0;}
void mmi_page_finish(void){s.page=0;shut();s.dead=1;}
void mmi_status_attach(struct mmi_video_output *out){
 const char *e=getenv("MMI_STATUS_PAGE");
 if(!out||!out->open||!out->picture||!out->close||s.attached)return;
 s.real=*out;out->context=NULL;out->open=w_open;out->picture=w_picture;out->close=w_close;
 clock_gettime(CLOCK_MONOTONIC,&s.first);s.last=s.first;
 s.attached=1;s.drawn_step=-1;
 if(e&&!strcmp(e,"0")){s.dead=1;puts("status_page=off");}
}
void mmi_status_stage(const char *stage){
 unsigned i;
 if(!stage)return;
 snprintf(s.stage,sizeof s.stage,"%s",stage);
 for(i=0;i<sizeof map/sizeof *map;i++)if(!strcmp(stage,map[i].stage)){if(map[i].step>s.step)s.step=map[i].step;break;}
 if(!s.attached||s.video||s.dead)return;
 /* a page costs about a quarter of a second: only when the step changes, or now and then */
 if(s.step==s.drawn_step&&ms_since(&s.last)<2500)return;
 mmi_status_render(s.buf?s.buf:(s.buf=malloc(W*H*3/2)),s.step,0,s.stage,(unsigned)(ms_since(&s.first)/1000),getenv("MMI_STATUS_FILE"),0,0);
 if(!s.buf){s.dead=1;return;}
 if(!show())s.drawn_step=s.step;
}
void mmi_status_finish(int rc,const char *stage,int hurry){
 if(!s.attached)return;
 if(s.opened&&!s.video&&!s.dead){
  if(rc&&!hurry&&s.buf){
   mmi_status_render(s.buf,s.step,1,stage?stage:s.stage,(unsigned)(ms_since(&s.first)/1000),getenv("MMI_STATUS_FILE"),0,rc);
   if(!show()){puts("status_page=stopped_shown");sleep(4);}
  }
  shut();
 }
 if(s.buf){free(s.buf);s.buf=NULL;}
 s.dead=1;
}
/* The text may change while it is shown (an install says how far it is). Ends after `seconds`, or when the file is gone
 * for two looks: a new text takes the file's name, so one miss means nothing. */
int mmi_status_notice(struct mmi_video_output *out,const char *file,unsigned seconds){
 char was[8][72],now[8][72];int n=0,missing=0;
 mmi_status_attach(out);
 if(!s.attached||s.dead||!(s.buf=malloc(W*H*3/2)))return -1;
 memset(was,0,sizeof was);lines(file,was,8);
 mmi_status_render(s.buf,0,0,"",0,file,1,0);
 if(show())return -1;
 while(seconds--){
  sleep(1);
  if(access(file,F_OK)){if(++missing>1)break;continue;}
  missing=0;memset(now,0,sizeof now);n=lines(file,now,8);
  if(!n||!memcmp(was,now,sizeof was))continue;
  memcpy(was,now,sizeof was);mmi_status_render(s.buf,0,0,"",0,file,1,0);
  if(show())return -1;
 }
 shut();free(s.buf);s.buf=NULL;s.dead=1;return 0;
}
