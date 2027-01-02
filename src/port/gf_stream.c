#define _QNX_SOURCE 1
/* Local video experiment: owned surfaces only, observed-state restoration. */
#define _POSIX_C_SOURCE 200112L
#include <stdint.h>
#include "gf_stream.h"
#include <libavutil/buffer.h>
#include "oem_player.h"
#include "dirty.h"
#include <dlfcn.h>
#include <spawn.h>
#include <sys/neutrino.h>
#include <sys/wait.h>
#include <devctl.h>
#include <time.h>
#include <signal.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/utsname.h>
#include <sys/mman.h>
extern int mem_offset64(const void *,int,size_t,off64_t *,size_t *); /* hidden by the feature settings of this file */

#define printf(...) fprintf(stderr,__VA_ARGS__)
#define puts(s) fprintf(stderr,"%s\n",s)
static uint32_t step(uint32_t c,unsigned char b) {
 unsigned i;c^=(uint32_t)b<<24;for(i=0;i<8;i++)c=(c<<1)^((c&UINT32_C(0x80000000))?UINT32_C(0x04c11db7):0);return c;
}

#define TEST_ID 5066057
/* where drawing is right now, so that a graphics call that never comes back can be named and the program can let go of the
 * screen: seen once at the desk (29 Dec 2026), between getting the buffer and showing it */
static volatile unsigned draw_step,draw_since; /* 0: not drawing; since: milliseconds */
static const char *const step_name[]={"none","get_buffer","convert","send_begin","send_image","send_finish","scale_begin","scale","scale_finish","show"};
#define STEP(n) (draw_step=(n))
static int timeout_message(void) {
 uint64_t t=UINT64_C(500000000);
 return TimerTimeout(CLOCK_MONOTONIC,_NTO_TIMEOUT_SEND|_NTO_TIMEOUT_REPLY,NULL,&t,NULL);
}
static int snapshot(char *s,size_t size) {
 int fd;ssize_t n;fd=open("/dev/layermanager",O_RDONLY|O_NONBLOCK);if(fd<0)return -1;
 if(timeout_message()==-1){close(fd);return -1;}n=read(fd,s,size-1);close(fd);
 if(n<=0 || (size_t)n>=size-1)return -1;s[n]=0;
 return strstr(s,"Displayables")&&strstr(s,"Displays")?0:-1;
}
static int control(uint32_t cmd,void *p,size_t size) {
 int fd,rc;fd=open("/dev/layermanager",O_RDWR|O_NONBLOCK);if(fd<0)return -1;
 if(timeout_message()==-1){close(fd);return -1;}rc=devctl(fd,(int)cmd,p,size,NULL);close(fd);return rc;
}


static uint32_t original_id;
static int show_one(uint32_t id) {uint32_t p[3]={0,1,0};p[2]=id;return control(UINT32_C(0x800c0505),p,12);}
static uint32_t load32(const unsigned char *p) {return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static uint64_t now_ns(void) {struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000000000+(unsigned)t.tv_nsec;}
static unsigned char clamp8(int x) {return x<0?0:x>255?255:(unsigned char)x;}
static struct backend {
 void *lib,*dev,*surface[2],*ctx[2];int sid[2],shown;unsigned frames;uint64_t started;
 unsigned char *rgba;
 int fast;void *src,*sc;unsigned sw,sh;
 uint64_t convert_ns,draw_ns,upload_ns;
 int (*create)(void **,void *,int,int,uint32_t,const void *,unsigned);
 int (*scale)(void *,void *,void *,int,int,int,int,int,int,int,int);
 int (*dev_attach)(void **,const char *,void *);void (*dev_detach)(void *);
 int (*surface_attach)(void **,void *,uint32_t);void (*surface_free)(void *);void *(*surface_info)(void *,void *);
 int (*context_create)(void **);void (*context_free)(void *);int (*context_surface)(void *,void *);
 int (*begin)(void *);void (*end)(void *);int (*finish)(void *);
 int (*image)(void *,const unsigned char *,uint32_t,unsigned,int,int,unsigned,unsigned,unsigned);
} g;
static int display_error(const char *step_name,int rc){
 fprintf(stderr,"display_failure=%s rc=%d\n",step_name,rc);return -1;
}
static int foreground(const char *,uint32_t *);
static int guard_alive(void);
static int layers_clear(const char *display){
 int i;
 for(i=1;i<8;i++){
  char name[40];const char *nl,*na,*line;
  snprintf(name,sizeof name,"Layer %d -> gf index:",i);
  line=strstr(display,name);
  if(!line)return display_error("layer_layout",i);
  nl=strchr(line,10);na=strstr(line,"state: not attached");
  if(!nl||!na||na>nl)return display_error("layer_busy",i);
 }
 return 0;
}
static int still_original(void){
 static char state[32768];uint32_t id;const char *d;
 if(snapshot(state,sizeof state))return display_error("present_snapshot",0);
 d=strstr(state,"The displays are not locked");
 if(!d||foreground(d,&id)||id!=original_id)return display_error("foreground_changed",0);
 if(!strstr(state,"Displayable id: 5066057\n"))return display_error("display_lost",0);
 return layers_clear(d);
}
static int good_size(unsigned w,unsigned h){return (w==800&&h==480)||(w==720&&h==432)||(w==640&&h==384);}
/* Drawing by way of a master copy in graphics memory: only the changed parts
 * are sent, once, and the graphics chip enlarges and copies the whole picture
 * to the screen buffer. If that fails or is slow the parts go straight to the
 * screen buffers as before. MMI_MASTER=0 turns it off. */
static void choose_scale(void){
 void *a=dlsym(g.lib,"gf_surface_create"),*b=dlsym(g.lib,"gf_draw_blitscaled");const char *e=getenv("MMI_MASTER");
 if((!e||strcmp(e,"0"))&&a&&b&&sizeof(a)==sizeof(g.create)&&sizeof(b)==sizeof(g.scale)){
  memcpy(&g.create,&a,sizeof a);memcpy(&g.scale,&b,sizeof b);g.fast=1;
 }
 printf("display_master=%s\n",g.fast?"try":"off");
}
/* Keep all luma samples. One chroma pair serves a 2x2 pixel block.
 * Stage up to 72 source rows or 60 output rows before reuse. */
/* Full 8-bit YUV gives channels between -277 and 534.
 * Bias the table once instead of branching on each colour component. */
static unsigned char saturate[896];
static void prepare_rgb(void){
 unsigned i;if(saturate[895])return;
 for(i=0;i<896;i++)saturate[i]=clamp8((int)i-320);
}
/* 0: pixels from 16 to 235 (our own pages), 1: from 0 to 255 (what an iPhone sends) */
static int full_range;static int ky=298,k0=320*256-4640,kb=516,kgu=100,kgv=208,kr=409;
static void set_range(int full){
 full=!!full;if(full==full_range)return;full_range=full;
 ky=full?256:298;k0=full?320*256+128:320*256-4640;kb=full?454:516;kgu=full?88:100;kgv=full?183:208;kr=full?359:409;
}
static __inline__ __attribute__((always_inline)) uint32_t rgb(unsigned y,int blue,int green,int red){
 int c=ky*(int)y+k0;
 return UINT32_C(0xff000000)|saturate[(c+blue)>>8]|
  ((uint32_t)saturate[(c+green)>>8]<<8)|((uint32_t)saturate[(c+red)>>8]<<16);
}
/* columns x0 to x0+cols (both even) of these rows, at their own place in the staging picture */
static void native_pairs(const struct cp_h264_picture *p,unsigned first,unsigned count,unsigned x0,unsigned cols){
 unsigned y,x,w=p->width,area=w*p->height;
 uint32_t *dst=(uint32_t*)g.rgba;prepare_rgb();
 for(y=first;y<first+count;y+=2){
  const unsigned char *l=p->i420+y*w,*u=p->i420+area+y*w/4+x0/2,*v=u+area/4;
  for(x=x0;x<x0+cols;x+=2){
   int d=(int)*u++-128,e=(int)*v++-128,b=kb*d,a=-kgu*d-kgv*e,r=kr*e;
   dst[x]=rgb(l[x],b,a,r);dst[x+1]=rgb(l[x+1],b,a,r);
   dst[w+x]=rgb(l[w+x],b,a,r);dst[w+x+1]=rgb(l[w+x+1],b,a,r);
  }
  dst+=2*w;
 }
}
typedef uint32_t __attribute__((may_alias)) mmi_rgb_word;
static __inline__ int flat_eight(const unsigned char *l,unsigned w,
                               const unsigned char *u,const unsigned char *v){
 uint32_t top=*(const mmi_rgb_word*)(const void*)l;
 uint32_t bot=*(const mmi_rgb_word*)(const void*)(l+w);
 return top==bot && !((top^(top>>8))&UINT32_C(0xffffff)) && u[0]==u[1] && v[0]==v[1];
}
/* Sample a 4 by 4 grid. This only selects a converter. Every group is
 * checked again before sharing a colour, including the two U,V pairs. */
static int enough_flat(const struct cp_h264_picture *p,unsigned first,unsigned count,unsigned x0,unsigned cols){
 unsigned w=p->width,area=w*p->height,i,j,hits=0;
 if(((uintptr_t)(p->i420+x0)|w|cols)&3 || count<8 || cols<16)return 0;
 for(i=0;i<4;i++){
  unsigned y=first+(((2*i+1)*count/8)&~1u);
  const unsigned char *l=p->i420+y*w,*u=p->i420+area+y*w/4;
  for(j=0;j<4;j++){
   unsigned x=x0+(((2*j+1)*cols/8)&~3u);
   if(flat_eight(l+x,w,u+x/2,u+area/4+x/2) && ++hits==4)return 1;
  }
 }
 return 0;
}
/* bytes per pixel of the master copy: MMI_DEPTH=16 sends half as much. The screen itself always has 32 bits, the chip converts */
static unsigned depth=4;
#ifdef __SH4__
#include "sh4_rgb.h"
/* the hand-written converter works on groups of eight pixels at whole cache lines: a part is widened to them. The extra
 * pixels are right too, only the asked part is sent. 0 = not possible, use the C below. MMI_RGB=c turns it off */
static int asm_part(const struct cp_h264_picture *p,unsigned first,unsigned count,unsigned x0,unsigned cols){
 static int off=-1;unsigned y,w=p->width,area=w*p->height,x1=(x0+cols+7)&~7u;uint32_t *dst=(uint32_t*)g.rgba;
 if(off<0){const char *e=getenv("MMI_RGB");off=e&&*e=='c';}
 x0&=~7u;
 const struct sh4_rgb_tables *tab;
 if(off||(w&7)||(area&15)||((first|count)&1)||!cols||x1>w||((uintptr_t)p->i420&3)||((uintptr_t)dst&31))return 0;
 tab=sr_prepare(full_range);
 for(y=first;y<first+count;y+=2,dst+=2*w){
  const unsigned char *l=p->i420+y*w,*u=p->i420+area+y/2*(w/2)+x0/2;
  mmi_sh4_rgb(l+x0,l+w+x0,u,u+area/4,dst+x0,dst+w+x0,dst+x1,tab);
 }
 return 1;
}
/* the same from a picture still in the decoder's own memory (lines longer than the picture). x0 and x1 multiples of 16.
 * depth 2: 16-bit colour, lines of 2 bytes a pixel */
static int asm_planes(const struct cp_h264_picture *p,unsigned first,unsigned count,unsigned x0,unsigned x1){
 unsigned y,w=p->width;uint32_t *dst=(uint32_t*)g.rgba;uint16_t *half=(uint16_t*)g.rgba;const struct sh4_rgb_tables *tab=sr_make(p->full_range,8*depth);
 for(y=first;y<first+count;y+=2,dst+=2*w,half+=2*w){
  const unsigned char *l=p->i420+y*p->stride+x0;unsigned c=y/2*p->cstride+x0/2;
  if(depth==2)mmi_sh4_rgb16(l,l+p->stride,p->u+c,p->v+c,half+x0,half+w+x0,half+x1,tab);
  else mmi_sh4_rgb(l,l+p->stride,p->u+c,p->v+c,dst+x0,dst+w+x0,dst+x1,tab);
 }
 return 1;
}
static int planes_ok(const struct cp_h264_picture *p){
 static int off=-1;if(off<0){const char *e=getenv("MMI_RGB"),*b=getenv("MMI_BLOCKS");off=(e&&*e=='c')||(b&&*b=='0');}
 return !off&&p->stride&&p->ids&&!(p->width&15)&&!(p->height&15)&&!(((uintptr_t)p->i420|(uintptr_t)p->u|(uintptr_t)p->v|p->stride|p->cstride)&3)&&!((uintptr_t)g.rgba&31);
}
#else
#define asm_part(p,f,n,x,c) 0
#define asm_planes(p,f,n,x,y) 0
#define planes_ok(p) 0
#endif
static void native_part(const struct cp_h264_picture *p,unsigned first,unsigned count,unsigned x0,unsigned cols){
 unsigned y,x,w=p->width,area=w*p->height;
 uint32_t *dst=(uint32_t*)g.rgba;
 if(asm_part(p,first,count,x0,cols))return;
 if(!enough_flat(p,first,count,x0,cols)){
  native_pairs(p,first,count,x0,cols);
  return;
 }
 prepare_rgb();
 for(y=first;y<first+count;y+=2){
  const unsigned char *l=p->i420+y*w,*u=p->i420+area+y*w/4+x0/2,*v=u+area/4;
  for(x=x0;x<x0+cols;x+=4,u+=2,v+=2){
   if(flat_eight(l+x,w,u,v)){
    int d=(int)*u-128,e=(int)*v-128;
    uint32_t pix=rgb(l[x],kb*d,-kgu*d-kgv*e,kr*e);
    dst[x]=dst[x+1]=dst[x+2]=dst[x+3]=pix;
    dst[w+x]=dst[w+x+1]=dst[w+x+2]=dst[w+x+3]=pix;
   }else{
    unsigned k;
    for(k=0;k<2;k++){
     unsigned j=x+2*k;
     int d=(int)u[k]-128,e=(int)v[k]-128,b=kb*d,a=-kgu*d-kgv*e,r=kr*e;
     dst[j]=rgb(l[j],b,a,r);dst[j+1]=rgb(l[j+1],b,a,r);
     dst[w+j]=rgb(l[w+j],b,a,r);dst[w+j+1]=rgb(l[w+j+1],b,a,r);
    }
   }
  }
  dst+=2*w;
 }
}
static void native_rows(const struct cp_h264_picture *p,unsigned first,unsigned count){native_part(p,first,count,0,p->width);}
static void full_rows(const struct cp_h264_picture *p,unsigned first){
 unsigned y,x,w=p->width,area=w*p->height;
 uint32_t *dst=(uint32_t*)g.rgba;prepare_rgb();
 if(w==800){native_rows(p,first,60);return;}
 for(y=first;y<first+60;y++){
  unsigned sy=y*9/10;
  const unsigned char *l=p->i420+sy*w,*u=p->i420+area+(sy/2)*(w/2),*v=u+area/4;
  for(x=0;x<720;x++){
   int d=(int)u[x>>1]-128,e=(int)v[x>>1]-128;
   uint32_t pix=rgb(l[x],kb*d,-kgu*d-kgv*e,kr*e);
   *dst++=pix;if(x%9==0)*dst++=pix;
  }
 }
}

static int upload(void *ctx,unsigned width,unsigned y,unsigned height){
 int rc;uint64_t start=now_ns();
 if(g.begin(ctx))return -1;
 rc=g.image(ctx,g.rgba,0x1420,width*4,0,y,width,height,0);
 if(!rc)rc=g.finish(ctx);
 g.end(ctx);g.upload_ns+=now_ns()-start;return rc;
}
/* Only what changed since this screen buffer was last drawn is written: a
 * whole picture takes about 180 ms on the car and most pictures change
 * little. There are two buffers, so each has its own copy of what it holds.
 * Every ten seconds a buffer is drawn in full, in case something else drew
 * on it. MMI_DRAW=full turns this off. */
#define DRAW_SAME 2u
static unsigned char *held[2];static int holds[2],held_full[2],draw_all=-1;static uint64_t drawn_full[2];
static unsigned long long sent_px;static int master_all;
static int upload_at(void *ctx,unsigned across,unsigned x,unsigned y,unsigned width,unsigned height){
 int rc;uint64_t start=now_ns();
 STEP(3);if(g.begin(ctx))return -1;
 STEP(4);rc=ctx==g.sc&&depth==2?g.image(ctx,g.rgba+2*x,0x1110,across*2,x,y,width,height,0):g.image(ctx,g.rgba+4*x,0x1420,across*4,x,y,width,height,0);
 STEP(5);if(!rc)rc=g.finish(ctx);
 g.end(ctx);g.upload_ns+=now_ns()-start;return rc;
}
static int paint_changed(void *ctx,const struct cp_h264_picture *p,int slot){
 unsigned at=0;struct mmi_dirty_run run;uint64_t t;int rc;
 while(mmi_dirty_next(p->i420,held[slot],800,480,&at,&run)){
  t=now_ns();native_part(p,run.y,run.rows,run.x,run.width);g.convert_ns+=now_ns()-t;
  rc=upload_at(ctx,800,run.x,run.y,run.width,run.rows);
  if(rc)return display_error("draw_part",rc);
  mmi_dirty_keep(held[slot],p->i420,800,480,&run);sent_px+=(unsigned long long)run.width*run.rows;
 }
 return 0;
}
static unsigned char *kept;static unsigned kept_w,kept_h;static uint64_t blit_ns;static unsigned blits;
/* Pictures that say per 16x16 block whether it is the same as before. Only the others are compared with what the screen
 * has (with the same tolerance), and changed blocks are sent as few, tight rectangles. */
static unsigned block_id[50*30][3],block_serial,block_ok,looked,rects;static int kept_full;
struct area{unsigned x0,x1,y0,y1;};
/* Only what changed is also enough for the chip's copy from the master to the screen. There are two screen buffers that take turns, so
 * each remembers, per 16x16 block of the master, what was sent to the master since that buffer was last drawn.
 * MMI_COPY: full (default) = always all of it; parts = only these; check = parts, and every pixel compared with a full copy (slow).
 * With parts the first copies are compared as well, every eighth line: the real driver might treat edges or the clip otherwise than the
 * emulator's. One difference, or parts that take as long as full copies, and it is full copies from then on. All of it again after ten seconds, in case something else drew there. */
static unsigned char owed[2][50*30];static int copy_way=-1,copy_ok[2],copy_vol[2],copy_seen[2],copy_after[2];static uint64_t copy_full[2],copy_ns[2];static unsigned copy_n[2];static void *copy_old[2];
static unsigned copies_part,copies_full,copy_rects;static unsigned long long copy_px;static void *ref_sf,*ref_ctx;
static int (*copy_clip)(void *,int,int,int,int);static void (*copy_unclip)(void *);
static void copy_mark(unsigned w,unsigned h,unsigned x,unsigned y,unsigned cols,unsigned rows){
 unsigned W=w/16,H=h/16,i,x1=(x+cols+15)/16,y1=(y+rows+15)/16;
 if(copy_way<1)return;
 if(x1>W)x1=W;if(y1>H)y1=H;
 for(y/=16;y<y1;y++)for(i=x/16;i<x1;i++)owed[0][y*W+i]=owed[1][y*W+i]=1;
}
/* the two rectangles that grow least when they become one */
static unsigned copy_join(struct area *a,unsigned n){
 unsigned i,j,bi=0,bj=1,best=~0u;struct area u;
#define SIZE_OF(q) (((q).x1-(q).x0)*((q).y1-(q).y0))
 for(i=0;i<n;i++)for(j=i+1;j<n;j++){
  int d;u.x0=a[i].x0<a[j].x0?a[i].x0:a[j].x0;u.x1=a[i].x1>a[j].x1?a[i].x1:a[j].x1;u.y0=a[i].y0<a[j].y0?a[i].y0:a[j].y0;u.y1=a[i].y1>a[j].y1?a[i].y1:a[j].y1;
  d=(int)SIZE_OF(u)-(int)SIZE_OF(a[i])-(int)SIZE_OF(a[j]);if(d<0)d=0;
  if((unsigned)d<best){best=(unsigned)d;bi=i;bj=j;}
 }
 if(a[bj].x0<a[bi].x0)a[bi].x0=a[bj].x0;if(a[bj].x1>a[bi].x1)a[bi].x1=a[bj].x1;if(a[bj].y0<a[bi].y0)a[bi].y0=a[bj].y0;if(a[bj].y1>a[bi].y1)a[bi].y1=a[bj].y1;
 a[bj]=a[n-1];return n-1;
}
/* owed blocks of one buffer as at most `most` rectangles (room for three times as many); 0: so much that everything is copied */
static unsigned copy_list(const unsigned char *o,unsigned W,unsigned H,struct area *a,unsigned most){
 unsigned x,y,n=0,k,sum=0;
 for(y=0;y<H;y++)for(x=0;x<W;){
  unsigned x0,x1,gap=0;
  while(x<W&&!o[y*W+x])x++;
  if(x==W)break;
  x0=x;x1=x+1;
  for(;x<W&&gap<=4;x++)if(o[y*W+x]){x1=x+1;gap=0;}else gap++;
  x=x1;
  for(k=0;k<n;k++)if(a[k].y1==y){                     /* go on downwards when that adds little */
   unsigned l=a[k].x0<x0?a[k].x0:x0,m=a[k].x1>x1?a[k].x1:x1,d=y-a[k].y0;
   if((m-l)*(d+1)<=(a[k].x1-a[k].x0)*d+(x1-x0)+6){a[k].x0=l;a[k].x1=m;a[k].y1=y+1;break;}
  }
  if(k<n)continue;
  if(n==3*most)n=copy_join(a,n);
  a[n].x0=x0;a[n].x1=x1;a[n].y0=y;a[n++].y1=y+1;
 }
 while(n>most)n=copy_join(a,n);
 for(k=0;k<n;k++)sum+=SIZE_OF(a[k]);
 return sum*10>W*H*6?0:n;
}
/* blocks -> pixels that are whole steps of the enlarging (4 to 5, 9 to 10, 1 to 1), with one step more all around for a chip that smooths */
static void copy_grow(struct area *a,unsigned w,unsigned h){
 unsigned u=w==640?4:w==720?9:1;
 a->x0=a->x0*16/u;a->x0=a->x0?(a->x0-1)*u:0;a->y0=a->y0*16/u;a->y0=a->y0?(a->y0-1)*u:0;
 a->x1=((a->x1*16+u-1)/u+1)*u;if(a->x1>w)a->x1=w;a->y1=((a->y1*16+u-1)/u+1)*u;if(a->y1>h)a->y1=h;
}
/* memory the processor can really read, as both the library and the memory manager say */
static const volatile unsigned char *copy_memory(void *sf,unsigned *stride){
 union{uint32_t v[40];unsigned char b[160];}i;off64_t a=0,z=0;size_t c;unsigned char *p;uint64_t pa;
 memset(&i,0,sizeof i);if(g.surface_info(sf,i.b)!=i.b)return NULL;
 memcpy(&p,&i.v[5],sizeof p);memcpy(&pa,&i.v[6],sizeof pa);*stride=i.v[4];
 if(!p||p==(unsigned char*)-1||i.v[2]!=480||i.v[3]!=0x1420||*stride<3200||(uintptr_t)p&3)return NULL;
 if((mem_offset64(p,NOFD,1,&a,&c)==-1&&errno!=EAGAIN)||(mem_offset64(p+*stride*480-1,NOFD,1,&z,&c)==-1&&errno!=EAGAIN)||(uint64_t)a!=pa||z-a!=(off64_t)*stride*480-1)return NULL;
 return p;
}
/* this buffer against a full copy made elsewhere, every step-th line from first on. 0 same, 1 differs, -1 cannot tell */
static int copy_compare(int slot,unsigned w,unsigned h,unsigned first,unsigned step){
 const volatile unsigned char *a,*b;unsigned x,y,sa,sb,bad=0,fx=0,fy=0;int rc;
 if(!ref_sf&&(g.create(&ref_sf,g.dev,800,480,0x1420,NULL,0)||!ref_sf||g.context_create(&ref_ctx)||!ref_ctx||g.context_surface(ref_ctx,ref_sf)))return -1;
 if(!(a=copy_memory(g.surface[slot],&sa))||!(b=copy_memory(ref_sf,&sb)))return -1;
 if(g.begin(ref_ctx))return -1;
 rc=g.scale(ref_ctx,g.src,NULL,0,0,(int)w-1,(int)h-1,0,0,799,479);if(!rc)rc=g.finish(ref_ctx);
 g.end(ref_ctx);if(rc)return -1;
 for(y=first;y<480;y+=step){
  const volatile uint32_t *p=(const volatile uint32_t*)(const volatile void*)(a+y*sa),*q=(const volatile uint32_t*)(const volatile void*)(b+y*sb);
  for(x=0;x<800;x++)if((p[x]^q[x])&0xffffffu){if(!bad++){fx=x;fy=y;}}
 }
 if(bad)printf("copy_differs pixels=%u first=%u,%u lines=1/%u input=%ux%u\n",bad,fx,fy,step,w,h);
 return bad!=0;
}
static void ref_close(void){
 if(ref_ctx&&g.context_free)g.context_free(ref_ctx);
 if(ref_sf&&g.surface_free)g.surface_free(ref_sf);
 ref_sf=ref_ctx=NULL;
}
static void copy_say(void){
 if(copies_part)printf("copy_parts=%u full=%u rectangles=%u screen_pct=%u part_us=%u full_us=%u timed=%u/%u checked=%d+%d way=%d\n",copies_part,copies_full,copy_rects,
  (unsigned)(copy_px*100/((unsigned long long)copies_part*800*480)),copy_n[1]?(unsigned)(copy_ns[1]/copy_n[1]/1000):0,copy_n[0]?(unsigned)(copy_ns[0]/copy_n[0]/1000):0,
  copy_n[1],copy_n[0],copy_seen[0],copy_seen[1],copy_way);
}
static void copy_close(void){
 unsigned i;copy_say();ref_close();
 for(i=0;i<2;i++)if(copy_old[i]){g.context_free(copy_old[i]);copy_old[i]=NULL;}
 copy_way=-1;copies_part=copies_full=copy_rects=0;copy_px=0;
 memset(copy_ok,0,sizeof copy_ok);memset(copy_seen,0,sizeof copy_seen);memset(copy_after,0,sizeof copy_after);memset(copy_ns,0,sizeof copy_ns);memset(copy_n,0,sizeof copy_n);
}
/* Full copies from now on. The clip may be what went wrong, and nothing says whether taking it off worked: both buffers get new
 * contexts, which never had one. The old ones may still be in use by our callers and are freed at the end. */
static void copy_stop(const char *why){
 unsigned i;
 for(i=0;i<2;i++)if(g.ctx[i]&&!copy_old[i]){
  void *c=NULL;if(g.context_create(&c)||!c)continue;
  if(g.context_surface(c,g.surface[i])){g.context_free(c);continue;}
  copy_old[i]=g.ctx[i];g.ctx[i]=c;
 }
 printf("copy_check=%s full_copies_from_now\n",why);copy_say();copy_way=0;ref_close();
}
static int copy_whole(void *ctx,unsigned w,unsigned h){return g.scale(ctx,g.src,NULL,0,0,(int)w-1,(int)h-1,0,0,799,479);}
/* the chip's copy to one buffer, between begin and finish */
static int copy_screen(void *ctx,int slot,unsigned w,unsigned h,int want,int *in_parts){
 enum{MOST=8};struct area a[3*MOST];unsigned n=0,i;int rc=0,clipped=0;uint64_t t=now_ns();*in_parts=0;
 if(copy_way<0){const char *e=getenv("MMI_COPY");copy_way=e&&!strcmp(e,"parts")?1:e&&!strcmp(e,"check")?2:0;
  if(copy_way){void *c=dlsym(g.lib,"gf_context_set_clipping"),*d=dlsym(g.lib,"gf_context_disable_clipping");if(!c||!d)copy_way=0;else{memcpy(&copy_clip,&c,sizeof c);memcpy(&copy_unclip,&d,sizeof d);}
   printf("display_copy=%s\n",copy_way==2?"check":copy_way?"parts":"full");}}
 if(copy_way&&slot>=0&&slot<2){
  if(copy_ok[slot]&&g.shown&&!master_all&&!want&&!copy_vol[slot]&&t-copy_full[slot]<UINT64_C(10000000000))n=copy_list(owed[slot],w/16,h/16,a,MOST);
  copy_ok[slot]=0;                                    /* until the copy is done */
 }
 if(!n){rc=copy_whole(ctx,w,h);if(slot>=0&&slot<2)copy_full[slot]=t;copies_full++;return rc;}
 for(i=0;i<n&&!rc;i++){
  unsigned x0,y0,x1,y1;copy_grow(&a[i],w,h);x0=a[i].x0*800/w;x1=a[i].x1*800/w;y0=a[i].y0*800/w;y1=a[i].y1*800/w;
  if(w==800)rc=g.scale(ctx,g.src,NULL,(int)x0,(int)y0,(int)x1-1,(int)y1-1,(int)x0,(int)y0,(int)x1-1,(int)y1-1);
  else{
   /* the whole copy every time, but the chip may only write here. Enlarging just this part came out differently at 640x384: 4 to 5
    * puts every fifth pixel exactly between two, and the step is rounded another way for another size (emulator, 1 Jan 2027) */
   clipped=1;rc=copy_clip(ctx,(int)x0,(int)y0,(int)x1-1,(int)y1-1);if(!rc)rc=copy_whole(ctx,w,h);
  }
  copy_px+=(unsigned long long)(x1-x0)*(y1-y0);
 }
 if(clipped){int r=copy_clip(ctx,0,0,799,479);if(!rc)rc=r;copy_unclip(ctx);} /* disabling returns nothing; what is left in the register is not an error */
 copies_part++;copy_rects+=n;
 if(rc){*in_parts=-1;printf("copy_rc=%d\n",rc);return 0;}           /* copy_done does it again, in full */
 *in_parts=1;return 0;
}
/* a full copy outside copy_screen */
static int copy_again(int slot,unsigned w,unsigned h){
 int rc;void *c=g.ctx[slot];if(g.begin(c))return -1;
 rc=copy_whole(c,w,h);if(!rc)rc=g.finish(c);g.end(c);return rc;
}
/* after the chip has finished, took ns. Is this buffer what a full copy would have made it, and is it worth it? */
static int copy_done(int slot,unsigned w,unsigned h,int want,int in_parts,uint64_t ns,int phone){
 int c,part=in_parts!=0;if(!copy_way||slot<0||slot>1)return 0;
 if(in_parts<0){copy_stop("failed");return copy_again(slot,w,h);}
 /* only the phone's pictures, without the bar, and not the first copies of a session */
 if(phone&&!want&&copies_full>2){copy_ns[part]+=ns;copy_n[part]++;}
 if((copies_part+copies_full)%100==0)copy_say();
 memset(owed[slot],0,sizeof owed[slot]);
 if(!want&&(part||copy_after[slot]==1||copy_way==2)){
  c=0;
  if(copy_way==2)c=copy_compare(slot,w,h,0,1);
  /* the first two in parts per buffer, and the first full one after them. Lines 0, 8, .. and then 7, 15, .. : upper and lower edges */
  else if(!part||copy_seen[slot]<2)c=copy_compare(slot,w,h,part&&copy_seen[slot]?7:0,8);
  if(part){if(copy_seen[slot]<2)copy_seen[slot]++;if(!copy_after[slot])copy_after[slot]=1;}else if(copy_after[slot]==1)copy_after[slot]=2;
  if(c<0||(c&&copy_way==1)){copy_stop(c<0?"not_possible":part?"part_differs":"full_differs");return copy_again(slot,w,h);}
  if(copy_way==1&&ref_sf&&copy_seen[0]==2&&copy_seen[1]==2&&copy_after[0]==2&&copy_after[1]==2){puts("copy_check=same");ref_close();}
 }
 if(copy_way==1&&copy_n[1]>=20&&copy_n[0]>=2&&copy_ns[1]/copy_n[1]*10>=copy_ns[0]/copy_n[0]*8){copy_stop("slower");return 0;}
 copy_vol[slot]=want;copy_ok[slot]=1;return 0;
}
/* Writing to graphics memory without the graphics library's copy. MMI_SEND: gf (default) = the library copies;
 * pairs = 8 bytes at a time; burst = the converter writes through a cached view, every line of it leaves as one 32-byte burst.
 * Only when the surface's memory is what both the library and the memory manager say; otherwise the library does it. */
static int send_way=-1;static unsigned char *direct,*view;static unsigned direct_stride;static size_t view_size;static int direct_used;
static void direct_end(void){
 if(view){unsigned k;for(k=0;k<view_size;k+=32)__asm__ __volatile__("ocbp @%0"::"r"(view+k):"memory");munmap(view,view_size);}
 view=direct=NULL;
}
static void direct_begin(unsigned w,unsigned h){
 union{uint32_t v[40];unsigned char b[160];}i;off64_t a=0,z=0;size_t c;uint64_t pa;unsigned char *p;size_t n;
 direct_end();
 if(send_way<0){const char *e=getenv("MMI_SEND");send_way=e&&!strcmp(e,"burst")?2:e&&!strcmp(e,"pairs")?1:0;}
 if(!send_way)return;
 memset(&i,0,sizeof i);if(g.surface_info(g.src,i.b)!=i.b)goto no;
 direct_stride=i.v[4];memcpy(&p,&i.v[5],sizeof p);memcpy(&pa,&i.v[6],sizeof pa);n=(size_t)direct_stride*h;
 if(i.v[1]!=w||i.v[2]!=h||i.v[3]!=(depth==2?0x1110u:0x1420u)||direct_stride<depth*w||direct_stride&31||!p||p==(unsigned char*)-1||(uintptr_t)p&31)goto no;
 if((mem_offset64(p,NOFD,1,&a,&c)==-1&&errno!=EAGAIN)||(mem_offset64(p+n-1,NOFD,1,&z,&c)==-1&&errno!=EAGAIN)||z-a!=(off64_t)n-1||(uint64_t)a!=pa||a&31)goto no;
 if(send_way==2){view_size=n;view=mmap_device_memory(NULL,n,PROT_READ|PROT_WRITE,0,(uint64_t)a);if(view==MAP_FAILED||(uintptr_t)view&31){if(view!=MAP_FAILED)munmap(view,n);view=NULL;goto no;}}
 direct=p;printf("display_send=%s stride=%u surface=%ux%u format=%04x paddr=%08lx bytes=%lu\n",send_way==2?"burst":"pairs",direct_stride,(unsigned)i.v[1],(unsigned)i.v[2],(unsigned)i.v[3],(unsigned long)pa,(unsigned long)n);return;
no:
 printf("display_send=library asked=%d\n",send_way);send_way=0;
}
/* both 8-byte aligned, n a multiple of 32. Pairs of registers and double precision together are not defined, so the mode is set and put back */
static void copy_pairs(void *d,const void *s,unsigned n){
 uint32_t old,now;n/=32;__asm__ __volatile__("sts fpscr,%0":"=r"(old));now=(old&~0x00080000u)|0x00100000u;
 __asm__ __volatile__("lds %3,fpscr\n1:\tfmov.d @%1+,dr0\n\tfmov.d @%1+,dr2\n\tfmov.d @%1+,dr4\n\tfmov.d @%1+,dr6\n\tadd #32,%0\n\tfmov.d dr6,@-%0\n\tfmov.d dr4,@-%0\n\tfmov.d dr2,@-%0\n\tfmov.d dr0,@-%0\n\tdt %2\n\tbf/s 1b\n\t add #32,%0\n\tlds %4,fpscr":"+r"(d),"+r"(s),"+r"(n):"r"(now),"r"(old):"fr0","fr1","fr2","fr3","fr4","fr5","fr6","fr7","t","memory");
}
/* 1 = this area is in graphics memory now */
static int send_direct(const struct cp_h264_picture *p,const struct area *a){
 unsigned y,x0=a->x0*16,x1=a->x1*16;uint64_t t;const struct sh4_rgb_tables *tab;
 if(!direct)return 0;
 STEP(4);t=now_ns();
 if(send_way==2){
  tab=sr_make(p->full_range,8*depth);
  for(y=a->y0*16;y<a->y1*16;y+=2){
   const unsigned char *l=p->i420+y*p->stride+x0;unsigned c=y/2*p->cstride+x0/2;unsigned char *d=view+y*direct_stride+depth*x0;void *a1=d,*a2=d+direct_stride,*a3=d+depth*(x1-x0);
   if(depth==2)mmi_sh4_rgb16_push(l,l+p->stride,p->u+c,p->v+c,a1,a2,a3,tab);else mmi_sh4_rgb_push(l,l+p->stride,p->u+c,p->v+c,a1,a2,a3,tab);
  }
  g.convert_ns+=now_ns()-t;
 }else{
  asm_planes(p,a->y0*16,(a->y1-a->y0)*16,x0,x1);g.convert_ns+=now_ns()-t;t=now_ns();
  for(y=0;y<(a->y1-a->y0)*16;y++)copy_pairs(direct+(a->y0*16+y)*direct_stride+depth*x0,g.rgba+depth*(y*p->width+x0),depth*(x1-x0));
  g.upload_ns+=now_ns()-t;
 }
 direct_used=1;return 1;
}
/* before the chip reads what we wrote: everything must have left the processor and the bus bridge. Reading one word back waits for that */
static void direct_settle(void){if(direct_used){__asm__ __volatile__("synco":::"memory");(void)*(volatile uint32_t*)(void*)direct;direct_used=0;}}
static int send_area(const struct cp_h264_picture *p,const struct area *a){
 unsigned y,k,w=p->width,n=w*p->height;uint64_t t=now_ns();
 STEP(2);
 if(!send_direct(p,a)){
  asm_planes(p,a->y0*16,(a->y1-a->y0)*16,a->x0*16,a->x1*16);g.convert_ns+=now_ns()-t;
  if(upload_at(g.sc,w,a->x0*16,a->y0*16,(a->x1-a->x0)*16,(a->y1-a->y0)*16))return -1;
 }
 for(y=a->y0*16;y<a->y1*16;y++)memcpy(kept+y*w+a->x0*16,p->i420+y*p->stride+a->x0*16,(a->x1-a->x0)*16);
 for(k=0;k<2;k++)for(y=a->y0*8;y<a->y1*8;y++)memcpy(kept+n+k*(n/4)+y*(w/2)+a->x0*8,(k?p->v:p->u)+y*p->cstride+a->x0*8,(a->x1-a->x0)*8);
 copy_mark(w,p->height,a->x0*16,a->y0*16,(a->x1-a->x0)*16,(a->y1-a->y0)*16);
 sent_px+=(unsigned long long)(a->x1-a->x0)*(a->y1-a->y0)*256;rects++;return 0;
}
/* 0 sent something, 1 nothing to send, -1 failed */
static int paint_blocks(const struct cp_h264_picture *p){
 enum{MOST_OPEN=8,EXTRA=4,DEEP=4};
 struct area open[MOST_OPEN],now[MOST_OPEN];unsigned W=p->width/16,H=p->height/16,L=p->ids_width?p->ids_width:W,w=p->width,n=w*p->height,x,y,i,j,no=0,nn,any=0;
 int all=kept_w!=w||kept_h!=p->height||kept_full!=p->full_range;
 if(all){
  struct area a;a.x0=0;a.x1=W;
  for(a.y0=0;a.y0<H;a.y0=a.y1){a.y1=a.y0+DEEP<H?a.y0+DEEP:H;if(send_area(p,&a)){kept_w=0;return -1;}}
  for(i=0;i<W*H;i++){const unsigned *q=p->ids+4*(i/W*L+i%W);block_id[i][0]=q[0];block_id[i][1]=q[1];block_id[i][2]=q[2];}
  kept_w=w;kept_h=p->height;kept_full=p->full_range;block_serial=p->serial;block_ok=1;return 0;
 }
 if(block_serial!=p->serial)block_ok=0;
 for(y=0;y<H;y++){
  int in=0;nn=0;
  for(x=0;x<W;x++){
   const unsigned *q=p->ids+4*(y*L+x);unsigned *o=block_id[y*W+x];int c=0;
   if(!block_ok||q[0]!=o[0]||q[1]!=o[1]||q[2]!=o[2]){
    looked++;
    if(!block_ok||q[0]!=o[0])c=mmi_dirty_block(p->i420+y*16*p->stride+x*16,p->stride,kept+y*16*w+x*16,w,16);
    if(!c&&(!block_ok||q[1]!=o[1]))c=mmi_dirty_block(p->u+y*8*p->cstride+x*8,p->cstride,kept+n+y*8*(w/2)+x*8,w/2,8);
    if(!c&&(!block_ok||q[2]!=o[2]))c=mmi_dirty_block(p->v+y*8*p->cstride+x*8,p->cstride,kept+n+n/4+y*8*(w/2)+x*8,w/2,8);
    o[0]=q[0];o[1]=q[1];o[2]=q[2];
   }
   if(!c)continue;
   /* a small gap costs less than one more rectangle */
   if(in&&(x-now[nn-1].x1<=EXTRA||nn==MOST_OPEN))now[nn-1].x1=x+1;
   else{now[nn].x0=x;now[nn].x1=x+1;now[nn].y0=y;now[nn].y1=y+1;nn++;in=1;}
  }
  /* go on with a rectangle that ended one row above when that adds little */
  for(i=0;i<no;i++){
   for(j=0;j<nn;j++)if(now[j].y0==y&&open[i].y1==y){
    unsigned a=open[i].x0<now[j].x0?open[i].x0:now[j].x0,b=open[i].x1>now[j].x1?open[i].x1:now[j].x1,d=y-open[i].y0;
    if(d<DEEP&&(b-a)*(d+1)<=(open[i].x1-open[i].x0)*d+(now[j].x1-now[j].x0)+EXTRA){now[j].x0=a;now[j].x1=b;now[j].y0=open[i].y0;open[i].y1=0;break;}
   }
   if(open[i].y1){any=1;if(send_area(p,&open[i])){kept_w=0;return -1;}}
  }
  memcpy(open,now,nn*sizeof *now);no=nn;
 }
 for(i=0;i<no;i++){any=1;if(send_area(p,&open[i])){kept_w=0;return -1;}}
 block_serial=p->serial;block_ok=1;return any?0:1;
}
/* a part converted to 32 bits (pages of our own, FFmpeg's pictures) for a 16-bit master copy: packed in place, same chessboard */
typedef uint32_t __attribute__((may_alias)) word_any;typedef uint16_t __attribute__((may_alias)) half_any;
static void pack16(unsigned w,unsigned x0,unsigned cols,unsigned y0,unsigned rows){
 unsigned y,x;if(depth!=2)return;
 for(y=0;y<rows;y++){const word_any *s=(const word_any*)(void*)g.rgba+y*w+x0;half_any *d=(half_any*)(void*)g.rgba+y*w+x0;
  for(x=0;x<cols;x++){uint32_t c=*s++;unsigned up=(x0+x+y0+y)&1?4:0,r=(c>>16&255)+up,q=(c>>8&255)+up,b=(c&255)+up;if(r>255)r=255;if(q>255)q=255;if(b>255)b=255;q=q<2?0:q<254?q-2:q;*d++=(half_any)(r>>3<<11|q>>2<<5|b>>3);}}
}
/* The volume bar: its own small surface that the chip lays over the finished picture. vol_ask: level+1 and vol_end (ms) are
 * set by the main thread, the rest belongs to the drawing thread. A failure here only means no bar. */
#define VOL_W 384
#define VOL_H 48
extern void mmi_status_volume(unsigned *px,int w,int h,int level);
static unsigned vol_ask,vol_end;static int vol_has,vol_on,vol_off;static void *vol_src,*vol_ctx;
static int vol_now(void){unsigned e=__atomic_load_n(&vol_end,__ATOMIC_ACQUIRE),n=(unsigned)(now_ns()/1000000);return e&&(int)(e-n)>0?(int)__atomic_load_n(&vol_ask,__ATOMIC_ACQUIRE):0;}
static int vol_wants(void){return !vol_off&&g.fast&&vol_now()!=vol_on;}
typedef uint16_t __attribute__((__may_alias__)) vol_px16;
static int vol_ready(int want){
 static unsigned *px;static int d16;int rc;unsigned n;
 if(want==vol_has)return 0;
 if(!px&&!(px=memalign(32,VOL_W*VOL_H*4)))return -1;
 if(!vol_src)d16=!getenv("MMI_VOL_32");
 if(!vol_src&&(g.create(&vol_src,g.dev,VOL_W,VOL_H,d16?0x1110:0x1420,NULL,0)||!vol_src||g.context_create(&vol_ctx)||!vol_ctx||g.context_surface(vol_ctx,vol_src)))return -1;
 mmi_status_volume(px,VOL_W,VOL_H,want-1);
 /* solid pixels, in the picture's own 16-bit format: without the solid mark the bar came out black (emulator, 29 Dec) */
 for(n=0;n<VOL_W*VOL_H;n++){unsigned c=px[n];if(d16)((vol_px16*)(void*)px)[n]=(uint16_t)((c>>8&0xf800)|(c>>5&0x7e0)|(c>>3&31));else px[n]=c|0xff000000u;}
 if(g.begin(vol_ctx))return -1;
 rc=g.image(vol_ctx,(void*)px,d16?0x1110:0x1420,VOL_W*(d16?2:4),0,0,VOL_W,VOL_H,0);if(!rc)rc=g.finish(vol_ctx);
 g.end(vol_ctx);if(!rc)vol_has=want;
 return rc;
}
static void vol_close(void){
 if(vol_ctx&&g.context_free)g.context_free(vol_ctx);
 if(vol_src&&g.surface_free)g.surface_free(vol_src);
 vol_ctx=vol_src=NULL;vol_has=vol_on=0;
}
/* first half: the master copy gets what changed; no screen buffer is touched. 1 something changed, 0 nothing, -1 not possible */
static int master_take(const struct cp_h264_picture *p){
 unsigned at=0,w=p->width,h=p->height,parts=0;struct mmi_dirty_run run;uint64_t t;int rc;
 if(!g.src||g.sw!=w||g.sh!=h){
  direct_end();if(g.sc&&g.context_free)g.context_free(g.sc);
  if(g.src&&g.surface_free)g.surface_free(g.src);
  g.sc=g.src=NULL;kept_w=0;g.sw=w;g.sh=h;blits=0;blit_ns=0;copy_ok[0]=copy_ok[1]=0;
  {const char *e=getenv("MMI_DEPTH");depth=e&&!strcmp(e,"16")?2:4;}
again:
  rc=g.create(&g.src,g.dev,(int)w,(int)h,depth==2?0x1110:0x1420,NULL,0);
  if(rc||!g.src||g.context_create(&g.sc)||!g.sc||g.context_surface(g.sc,g.src)){printf("display_master=no_surface rc=%d depth=%u\n",rc,8*depth);
   if(depth==2){if(g.sc&&g.context_free)g.context_free(g.sc);if(g.src&&g.surface_free)g.surface_free(g.src);g.sc=g.src=NULL;depth=4;goto again;}
   return -1;}
  printf("display_depth=%u\n",8*depth);
  if(!kept)kept=malloc(800*480*3/2);
  if(!kept)return -1;
  direct_begin(w,h);
 }
 if(p->stride){int b=paint_blocks(p);if(b<0)return -1;parts=!b;}
 else if(kept_w!=w||kept_h!=h||kept_full!=p->full_range){
  /* first picture of this size: all of it */
  for(run.y=0;run.y<h;run.y+=run.rows){
   run.rows=h-run.y<48?h-run.y:48;
   t=now_ns();native_rows(p,run.y,run.rows);pack16(w,0,w,run.y,run.rows);g.convert_ns+=now_ns()-t;
   if(upload_at(g.sc,w,0,run.y,w,run.rows))return -1;
  }
  copy_mark(w,h,0,0,w,h);memcpy(kept,p->i420,w*h*3/2);kept_w=w;kept_h=h;kept_full=p->full_range;block_ok=0;sent_px+=(unsigned long long)w*h;parts=1;
 }else while(mmi_dirty_next(p->i420,kept,w,h,&at,&run)){
  t=now_ns();native_part(p,run.y,run.rows,run.x,run.width);pack16(w,run.x,run.width,run.y,run.rows);g.convert_ns+=now_ns()-t;
  if(upload_at(g.sc,w,run.x,run.y,run.width,run.rows))return -1;
  copy_mark(w,h,run.x,run.y,run.width,run.rows);mmi_dirty_keep(kept,p->i420,w,h,&run);sent_px+=(unsigned long long)run.width*run.rows;parts=1;block_ok=0;
 }
 return (int)parts;
}
static int taken=-1; /* what master_take said for this picture, when it was called ahead of time; -1: not called */
/* 0 drawn, 2 nothing changed so nothing to show, -1 not possible */
static int paint_master(void *ctx,const struct cp_h264_picture *p,int slot){
 int in_parts,rc,want,parts=taken;unsigned w=p->width,h=p->height;uint64_t t;
 taken=-1;if(parts<0&&(parts=master_take(p))<0)return -1;
 want=vol_off?0:vol_now();
 if(!parts&&g.shown&&!master_all&&want==vol_on)return 2;
 if(want&&vol_ready(want)){puts("volume_bar=not_possible");vol_off=1;want=0;}
 t=now_ns();
 direct_settle();STEP(6);if(g.begin(ctx))return -1;
 STEP(7);rc=copy_screen(ctx,slot,w,h,want,&in_parts);
 if(!rc&&want&&g.scale(ctx,vol_src,NULL,0,0,VOL_W-1,VOL_H-1,(800-VOL_W)/2,480-VOL_H-24,(800-VOL_W)/2+VOL_W-1,480-25)){puts("volume_bar=not_drawn");vol_off=1;}
 if(want&&!vol_on)printf("volume_bar=%d\n",want-1);
 vol_on=want;
 STEP(8);if(!rc)rc=g.finish(ctx);
 if(master_all)copy_ok[0]=copy_ok[1]=0;
 g.end(ctx);t=now_ns()-t;blit_ns+=t;++blits;master_all=0;if(!rc)rc=copy_done(slot,w,h,want,in_parts,t,p->phone);
 if(blits==1||blits==10||blits%100==0)printf("display_master=chip blits=%u blit_ms=%u input=%ux%u rc=%d\n",blits,(unsigned)(blit_ns/1000000),w,h,rc);
 if(rc)return -1;
 /* The other way (the processor enlarges and sends everything) takes about 180 ms a picture in the car. In the car (29 Dec,
  * session 4) the chip needed 101 ms a time while the connecting page was drawn, and was given up for the whole session. So:
  * only the phone's pictures count, and only when they are really slower than that other way. */
 if(!p->phone&&p->width==800){blits=0;blit_ns=0;}
 else if(blits==10&&blit_ns>UINT64_C(2500000000)){puts("display_master=slow");g.fast=0;}
 return 0;
}
/* nearest neighbour to 800x480 on the processor, for when the chip cannot */
static const unsigned char *enlarge(const struct cp_h264_picture *p){
 static unsigned char *big;const unsigned char *src=p->i420;unsigned char *dst;unsigned plane,step=p->width==640?4:9;
 if(!big&&!(big=malloc(800*480*3/2)))return NULL;
 dst=big;
 for(plane=0;plane<3;plane++){
  unsigned w=p->width>>(plane!=0),h=p->height>>(plane!=0),x,y;
  for(y=0;y<h;y++){
   unsigned char *row=dst;
   for(x=0;x<w;x+=step){*dst++=src[x];memcpy(dst,src+x,step);dst+=step;}
   if(y%step==0){unsigned n=(unsigned)(dst-row);memcpy(dst,row,n);dst+=n;}
   src+=w;
  }
 }
 return big;
}
static int paint(void *ctx,const struct cp_h264_picture *p,int slot){
 unsigned y;int rc;uint64_t t=now_ns();struct cp_h264_picture full;
 set_range(p->full_range);
 if(draw_all<0){const char *e=getenv("MMI_DRAW"),*k=getenv("MMI_DRAW_SAME");unsigned same=k&&*k>='0'&&*k<='8'&&!k[1]?(unsigned)(*k-'0'):DRAW_SAME;
  draw_all=e&&!strcmp(e,"full");mmi_dirty_tolerance(same);printf("display_draw=%s same=%u\n",draw_all?"full":"changed_parts",same);}
 /* only the quick way below knows pictures with gaps between their lines */
 if(p->stride&&(!g.fast||draw_all||!planes_ok(p))){
  static unsigned char *flat;if(!flat&&!(flat=malloc(800*480*3/2)))return -1;
  cp_h264_flatten(p,flat);full=*p;full.i420=flat;full.stride=0;full.ids=NULL;return paint(ctx,&full,slot);
 }
 if(g.fast&&!draw_all){
  rc=paint_master(ctx,p,slot);
  if(rc>=0){if(!rc)holds[0]=holds[1]=0;return rc;}
  g.fast=0;holds[0]=holds[1]=0;puts("display_master=given_up");
 }
 if(p->width!=800){full=*p;if(!(full.i420=enlarge(p)))return -1;full.width=full.visible_width=800;full.height=full.visible_height=480;p=&full;}
 if(!draw_all&&p->width==800&&p->height==480&&slot>=0&&slot<2){
  if(!held[slot])held[slot]=malloc(800*480*3/2);
  if(held[slot]&&holds[slot]&&held_full[slot]==p->full_range&&t-drawn_full[slot]<UINT64_C(10000000000))return paint_changed(ctx,p,slot);
  holds[slot]=0;
 }
 if(!g.frames)printf("detail_input=%ux%u target=800x480\n",p->width,p->height);
 for(y=0;y<480;y+=60){
  t=now_ns();full_rows(p,y);g.convert_ns+=now_ns()-t;
  rc=upload(ctx,800,y,60);
  if(rc)return display_error("draw_image",rc);
 }
 sent_px+=800*480;
 if(!draw_all&&p->width==800&&p->height==480&&slot>=0&&slot<2&&held[slot]){
  memcpy(held[slot],p->i420,800*480*3/2);held_full[slot]=p->full_range;holds[slot]=1;drawn_full[slot]=now_ns();
 }
 return 0;
}

static unsigned same_pictures;
/* counted apart, so that the rate on the screen cannot be confused with the
 * rate decoded: phone pictures taken in, replaced by a newer one before they
 * were drawn, without a visible change, decoded while the MMI was in front,
 * and really shown */
static struct {unsigned in,replaced,same,hidden,shown,queue_ms,press_ms,gap_ms,presses,unanswered;uint64_t shown_at;} seen;
static int ready_flag;static unsigned pressed_at; /* milliseconds; 0: none waiting */
#define GET(x) __atomic_load_n(&(x),__ATOMIC_ACQUIRE)
#define SET(x,y) __atomic_store_n(&(x),(y),__ATOMIC_RELEASE)
unsigned mmi_gf_stream_phone_shown(void){return GET(seen.shown);}
static uint64_t step_ns[3]; /* waiting for a free screen buffer, all of the painting, the swap */
/* MMI_SWAP=ahead: changing to the new picture waits for the display, 12 to 13 ms in the car. A small thread does that waiting, and
 * meanwhile the next picture is worked out and sent to the master copy, which the display does not use. Nothing else overlaps: the
 * next screen buffer is asked for, and everybody else touches the display, only after swap_wait. MMI_SWAP=now (default): as before. */
static struct {pthread_t id;int running,quit,busy,bad,phone,way;unsigned ahead,waited;uint64_t start,ns;pthread_mutex_t lock;pthread_cond_t go,done;}
 sw={.way=-1,.lock=PTHREAD_MUTEX_INITIALIZER,.go=PTHREAD_COND_INITIALIZER,.done=PTHREAD_COND_INITIALIZER};
/* One more picture is on the screen since n. shown_at is not written in one go on this processor: the swap thread writes it here, all
 * others only after swap_wait, while they hold held_screen, so nobody can hand over the next swap */
static void swap_count(int phone,uint64_t n){
 if(phone){unsigned gap=seen.shown_at?(unsigned)((n-seen.shown_at)/1000000):0;if(gap>seen.gap_ms)SET(seen.gap_ms,gap);seen.shown_at=n;
  {unsigned q=GET(pressed_at),w;if(q&&(int)((unsigned)(n/1000000)-q)>=0){SET(pressed_at,0);w=(unsigned)(n/1000000)-q;if(w<60000&&w>seen.press_ms)SET(seen.press_ms,w);}}
  SET(seen.shown,seen.shown+1);}
}
static void *swap_loop(void *v){
 (void)v;pthread_mutex_lock(&sw.lock);
 for(;;){
  uint32_t id=TEST_ID;int bad;uint64_t n;
  while(!sw.busy&&!sw.quit)pthread_cond_wait(&sw.go,&sw.lock);
  if(!sw.busy)break;
  pthread_mutex_unlock(&sw.lock);bad=control(UINT32_C(0x80040504),&id,4);pthread_mutex_lock(&sw.lock);
  n=now_ns();sw.ns+=n-sw.start;sw.bad|=bad!=0;sw.busy=0;
  if(!bad)swap_count(sw.phone,n);
  pthread_cond_broadcast(&sw.done);
 }
 pthread_mutex_unlock(&sw.lock);return NULL;
}
/* until the last change of pictures is over. -1: one of them failed */
static int swap_wait(void){
 int bad;if(!sw.running)return 0;
 pthread_mutex_lock(&sw.lock);if(sw.busy)sw.waited++;while(sw.busy)pthread_cond_wait(&sw.done,&sw.lock);bad=sw.bad;pthread_mutex_unlock(&sw.lock);
 return bad?-1:0;
}
static void swap_start(void){
 if(sw.way<0){const char *e=getenv("MMI_SWAP");sw.way=e&&!strcmp(e,"ahead");if(sw.way)puts("display_swap=ahead");}
 if(!sw.way||sw.running)return;
 sw.quit=sw.busy=sw.bad=0;if(pthread_create(&sw.id,NULL,swap_loop,NULL)){sw.way=0;puts("display_swap=not_started");return;}
 sw.running=1;
}
static void swap_stop(void){
 if(!sw.running)return;
 pthread_mutex_lock(&sw.lock);sw.quit=1;pthread_cond_signal(&sw.go);pthread_mutex_unlock(&sw.lock);
 pthread_join(sw.id,NULL);sw.running=0;printf("display_swap=ended ahead=%u waited=%u swaps_ms=%u bad=%d\n",sw.ahead,sw.waited,(unsigned)(sw.ns/1000000),sw.bad);sw.ahead=sw.waited=0;sw.ns=0;
}
static int draw_frame(void *unused,const struct cp_h264_picture *p) {
 struct {uint32_t v[4],guard;} vfb={{TEST_ID,UINT32_C(0xffffffff),0,0},UINT32_C(0xa55a5aa5)};
 union {uint32_t align;unsigned char b[128];} info;
 uint64_t start=now_ns();unsigned i;int slot;uint32_t id=TEST_ID;
 (void)unused;
 if(p->visible_width!=p->width||p->visible_height!=p->height||p->left||p->top||!good_size(p->width,p->height))return display_error("picture_shape",0);
 taken=-1;
 if(sw.running&&g.shown&&g.fast&&!draw_all&&(!p->stride||planes_ok(p))){
  int n;uint64_t s=now_ns();set_range(p->full_range);n=master_take(p);step_ns[1]+=now_ns()-s;
  if(n>=0){taken=n;sw.ahead++;
   if(!n&&!master_all&&(vol_off?0:vol_now())==vol_on){taken=-1;++same_pictures;if(p->phone)SET(seen.same,seen.same+1);g.draw_ns+=now_ns()-start;return 0;}}
 }
 {uint64_t s=now_ns();STEP(9);if(swap_wait())return display_error("swap",0);step_ns[2]+=now_ns()-s;}
 {uint64_t s=now_ns();
 STEP(1);if(control(UINT32_C(0xc0100503),vfb.v,16)||vfb.guard!=UINT32_C(0xa55a5aa5))return display_error("draw_buffer",0);
 step_ns[0]+=now_ns()-s;}
 slot=(int)vfb.v[1]==g.sid[0]?0:(int)vfb.v[1]==g.sid[1]?1:-1;if(slot<0)return display_error("surface_slot",0);
 if(!g.surface[slot]) {
  if(g.surface_attach(&g.surface[slot],g.dev,vfb.v[1])||!g.surface[slot])return display_error("surface_attach",0);
  memset(info.b,0xa5,128);if(g.surface_info(g.surface[slot],info.b)!=info.b)return display_error("surface_info",0);
  for(i=44;i<128;i++)if(info.b[i]!=0xa5)return display_error("surface_guard",0);
  if(load32(info.b)!=vfb.v[1]||load32(info.b+4)!=800||load32(info.b+8)!=480||load32(info.b+12)!=0x1420||load32(info.b+16)<3200)return display_error("surface_geometry",0);
  if(g.context_create(&g.ctx[slot])||!g.ctx[slot]||g.context_surface(g.ctx[slot],g.surface[slot]))return display_error("context",0);
 }
 {uint64_t s=now_ns();i=(unsigned)paint(g.ctx[slot],p,slot);step_ns[1]+=now_ns()-s;}if(i==2){++same_pictures;if(p->phone)SET(seen.same,seen.same+1);g.draw_ns+=now_ns()-start;return 0;}if(i)return -1;
 STEP(9);
 if(sw.running&&g.shown){
  if(p->phone&&!GET(seen.shown))printf("phone_picture_shown=1 input=%ux%u\n",p->width,p->height);
  pthread_mutex_lock(&sw.lock);sw.phone=p->phone;sw.start=now_ns();sw.busy=1;pthread_cond_signal(&sw.go);pthread_mutex_unlock(&sw.lock);
  g.draw_ns+=now_ns()-start;++g.frames;goto said;
 }
 {uint64_t s=now_ns();int bad=control(UINT32_C(0x80040504),&id,4);step_ns[2]+=now_ns()-s;if(bad)return display_error("swap",0);}
 if(!g.shown){if(still_original()||!guard_alive())return -1;g.shown=1;if(show_one(TEST_ID))return display_error("show",0);printf("display_frame_visible=1 source=%s\n",p->phone?"phone":"page");}
 g.draw_ns+=now_ns()-start;
 ++g.frames;SET(ready_flag,1);
 if(p->phone&&!seen.shown)printf("phone_picture_shown=1 input=%ux%u\n",p->width,p->height);
 swap_count(p->phone,now_ns());
said:
 if(g.frames%30==0)printf("draw_steps frames=%u buffer_ms=%u paint_ms=%u blit_ms=%u swap_ms=%u\n",g.frames,(unsigned)(step_ns[0]/1000000),(unsigned)(step_ns[1]/1000000),(unsigned)(blit_ns/1000000),(unsigned)(step_ns[2]/1000000));
 if(g.frames%30==0)printf("render_frames=%u elapsed_ms=%u render_ms=%u convert_ms=%u upload_ms=%u gf_scale=%d drawn_pct=%u\n",g.frames,(unsigned)((now_ns()-g.started)/1000000),(unsigned)(g.draw_ns/1000000),(unsigned)(g.convert_ns/1000000),(unsigned)(g.upload_ns/1000000),g.fast,(unsigned)(sent_px*100/((unsigned long long)g.frames*384000)));
 if(g.frames%15==0)printf("video_frames_presented=%u\n",g.frames);

 return 0;
}

static int frame(void *unused,const struct cp_h264_picture *p){
 static int hang=-2,n;int rc;unsigned m=(unsigned)(now_ns()/1000000);
 draw_since=m?m:1;
 if(hang==-2){const char *e=getenv("TEST_DRAW_HANG");hang=e?atoi(e):-1;} /* desk test of the safety net */
 if(hang>=0&&++n>hang){STEP(5);for(;;)sleep(60);}
 rc=draw_frame(unused,p);STEP(0);draw_since=0;return rc;
}
/* called all the time by the main thread. A picture that takes 8 seconds never comes: say where, and end at once. The
 * helper program then puts Audi's screen back, the launcher the rest */
void mmi_gf_stream_watch(void){
 unsigned s=draw_since,m=(unsigned)(now_ns()/1000000);
 if(!s||m-s<8000||m-s>0x7fffffffu)return;
 printf("draw_stuck=1 step=%s ms=%u frames=%u\n",step_name[draw_step<10?draw_step:0],m-s,g.frames);
 fflush(stderr);_exit(76);
}

static char saved_state[32768];static int registered,cleanup_result;
static long manager_pid;static pid_t restore_guard=-1;
static int continuous,guard_writer=-1;
static int foreground(const char *snapshot_text,uint32_t *id){
 const char *row=strstr(snapshot_text,"Layer 0 -> gf index: 7, state: attached to displayable:");
 unsigned current;
 if(!row||sscanf(row,"Layer 0 -> gf index: 7, state: attached to displayable: %u",&current)!=1)return -1;
 *id=(uint32_t)current;return 0;
}
/* On normal teardown the parent releases its display before closing the pipe.
 * On process exit the OS closes the writer even if the parent could not clean up. */
static int video_layer,vcap_on;
static int capture(int on){
 int data[2]={1,on},zero=0,rc;
 int fd=open("/dev/videoctrl",O_RDWR|O_NONBLOCK);if(fd<0)return -1;
 rc=timeout_message()==-1||devctl(fd,0x80080501,data,8,NULL);
 if(timeout_message()==-1||devctl(fd,0x8008050b,data,8,NULL))rc=-1;
 if(timeout_message()==-1||devctl(fd,0x80040507,&zero,4,NULL))rc=-1;
 close(fd);return rc;
}
/* Command pipe on child stdin, acknowledgements on stdout. An idle
 * child never opens a display. Only the verified original owner is restored. */
#define ORIGINAL_DISPLAY 16u
static int guard_armed,guard_ack=-1;
/* Check the owned PID before presenting. Do not signal a reaped PID. */
static int guard_alive(void){
 int status;pid_t rc;
 if(restore_guard<=0)return 0;
 do{rc=waitpid(restore_guard,&status,WNOHANG);}while(rc<0&&errno==EINTR);
 if(rc==0)return 1;
 if(rc==restore_guard||errno==ECHILD)restore_guard=-1;
 cleanup_result=-1;
 display_error("guard_lost",rc<0?errno:0);
 return 0;
}
static int write_byte(int fd,char msg){
 ssize_t n;
 do{n=write(fd,&msg,1);}while(n<0&&errno==EINTR);
 return n==1?0:-1;
}
static int wait_ack(char expected){
 unsigned i;char msg;
 for(i=0;i<150;i++){
  struct timespec delay={0,20000000};
  ssize_t n=read(guard_ack,&msg,1);
  if(n==1)return msg==expected?0:display_error("guard_protocol",0);
  if(!n)return display_error("guard_eof",0);
  if(errno!=EAGAIN&&errno!=EINTR)return display_error("guard_read",errno);
  nanosleep(&delay,NULL);
 }
 return display_error("guard_timeout",0);
}
static int notify_guard(char msg){
 struct sigaction ignore,prior;int err,rc;
 if(guard_writer<0||guard_ack<0)return display_error("guard_missing",0);
 memset(&ignore,0,sizeof ignore);ignore.sa_handler=SIG_IGN;sigemptyset(&ignore.sa_mask);
 if(sigaction(SIGPIPE,&ignore,&prior))return display_error("guard_signal",errno);
 rc=write_byte(guard_writer,msg);err=errno;
 if(sigaction(SIGPIPE,&prior,NULL))return display_error("guard_signal_restore",errno);
 if(rc)return display_error("guard_write",err);
 if(wait_ack(msg))return -1;
 guard_armed=msg=='S'||msg=='V';return 0;
}
int mmi_gf_guard_worker(int keep_running){
 static char observed[32768];char active=0,msg;
 uint32_t id=TEST_ID,current;unsigned elapsed=0;
 signal(SIGALRM,SIG_DFL);alarm(0);signal(SIGPIPE,SIG_IGN);
 if(write_byte(1,'R'))return 1;
 for(;;){
  ssize_t n=read(0,&msg,1);
  if(n==1){
   if(msg=='D'){active=0;elapsed=0;}
   else if((msg=='S'||msg=='V')&&!active)active=msg;
   else if(msg!='P'||active)break;
   if(!keep_running&&fcntl(0,F_SETFL,active?O_NONBLOCK:0)<0)break;
   if(write_byte(1,msg))break;
   continue;
  }
  if(!n)break;
  if(errno==EINTR)continue;
  if(!active||keep_running||errno!=EAGAIN||elapsed>=800)break;
  {struct timespec delay={0,10000000};nanosleep(&delay,NULL);}
  elapsed++;
 }
 close(0);close(1);
 if(!active)return 0;
 alarm(4);
 if(snapshot(observed,sizeof observed))return 1;
 if(!strstr(observed,"Displayable id: 5066057\n"))return 0;
 if(foreground(observed,&current))return 1;
 if(current==TEST_ID&&active=='V')capture(0);
 if(current==TEST_ID&&show_one(ORIGINAL_DISPLAY))return 1;
 return control(UINT32_C(0x80040501),&id,4)?1:0;
}
static void finish_guard(void){
 int status=0;pid_t waited=0;unsigned i;
 if(guard_writer>=0){close(guard_writer);guard_writer=-1;}
 if(guard_ack>=0){close(guard_ack);guard_ack=-1;}
 if(restore_guard<=0)return;
 for(i=0;i<300;i++){
  struct timespec delay={0,20000000};
  waited=waitpid(restore_guard,&status,WNOHANG);
  if(waited>0||(waited<0&&errno!=EINTR))break;
  nanosleep(&delay,NULL);
 }
 if(i==300){
  cleanup_result=-1;
  if(!kill(restore_guard,SIGKILL)){
   do{waited=waitpid(restore_guard,&status,0);}while(waited<0&&errno==EINTR);
  }
 }
 if(waited!=restore_guard||!WIFEXITED(status)||WEXITSTATUS(status))cleanup_result=-1;
 restore_guard=-1;guard_armed=0;
}
int mmi_gf_prepare_guard(const char *path,int keep_running){
 int cmd[2],ack[2],map[3],err;pid_t child;
 char *args[3],*env[1]={NULL};
 if(!path||*path!='/')return display_error("guard_path",0);
 if(restore_guard>0||guard_writer>=0)return display_error("guard_duplicate",0);
 /* An inherited explicit SIG_IGN on SIGCHLD prevents waitpid from
  * confirming the worker's exit. No child has been started here yet. */
 {
  struct sigaction sa;
  memset(&sa,0,sizeof sa);sa.sa_handler=SIG_DFL;sigemptyset(&sa.sa_mask);
  if(sigaction(SIGCHLD,&sa,NULL))return display_error("guard_sigchld",errno);
 }
 if(pipe(cmd))return display_error("guard_pipe",errno);
 if(pipe(ack)){err=errno;close(cmd[0]);close(cmd[1]);return display_error("guard_reply_pipe",err);}
 if(fcntl(cmd[1],F_SETFD,FD_CLOEXEC)<0||fcntl(ack[0],F_SETFD,FD_CLOEXEC)<0||
    fcntl(ack[0],F_SETFL,O_NONBLOCK)<0){
  err=errno;close(cmd[0]);close(cmd[1]);close(ack[0]);close(ack[1]);
  return display_error("guard_flags",err);
 }
 map[0]=cmd[0];map[1]=ack[1];map[2]=2;
 args[0]=(char*)path;args[1]=keep_running?"--display-guard":"--display-guard-trial";args[2]=NULL;
 child=spawn(path,3,map,NULL,args,env);err=errno;
 close(cmd[0]);close(ack[1]);
 if(child<=0){close(cmd[1]);close(ack[0]);return display_error("guard_spawn",err);}
 guard_writer=cmd[1];guard_ack=ack[0];restore_guard=child;
 if(wait_ack('R')||notify_guard('P')){finish_guard();return -1;}
 puts("display_guard=spawn_ready revision=rx22");return 0;
}

/* Which layer manager this is: for the log. An unknown one (another 3G+ version) is not refused; the display
 * test at the start and the guard that gives the screen back work without knowing it. */
static int fingerprint(void) {
 struct utsname u;char path[80];unsigned j;int fd;unsigned char bytes[2048];
 uint32_t left=210540,crc=0,tail;ssize_t n;
 if(uname(&u)||strcmp(u.sysname,"QNX")||strcmp(u.machine,"HB_SH7785")||manager_pid<2||manager_pid>100000000)return -1;
 snprintf(path,sizeof(path),"/proc/%ld/as",manager_pid);fd=open(path,O_RDONLY);if(fd<0)return -1;
 if(lseek(fd,(off_t)UINT32_C(134479872),SEEK_SET)==(off_t)-1){close(fd);puts("stream_lmgr_rx_match=0 unreadable=1");return 0;}
 while(left){n=read(fd,bytes,left>sizeof(bytes)?sizeof(bytes):left);if(n<=0){close(fd);puts("stream_lmgr_rx_match=0 other_size=1");return 0;}for(j=0;j<(unsigned)n;j++)crc=step(crc,bytes[j]);left-=(uint32_t)n;}
 close(fd);tail=210540;while(tail){crc=step(crc,(unsigned char)tail);tail>>=8;}crc=~crc;
 printf("stream_lmgr_rx_match=%u crc=%u\n",(crc==UINT32_C(2659042605)||crc==UINT32_C(3294353172)/* HN+R_EU_AU_K0942_4 */),(unsigned)crc);return 0;
}
/* Something of Audi's is on another layer (seen in the car on 31 Dec 2026, right after the start). Its line of the
 * layer list goes to the log, and the ids of what is visible: numbers only. Once for each different owner. */
static void busy_note(const char *displays){
 static char last[100];char now[100]="";const char *p,*e;int i;size_t n;
 for(i=1;i<8;i++){char name[40];snprintf(name,sizeof name,"Layer %d -> gf index:",i);
  if(!(p=strstr(displays,name))||!(e=strchr(p,10))||(strstr(p,"state: not attached")&&strstr(p,"state: not attached")<e))continue;
  for(n=0;n<2&&e&&strchr(e+1,10);n++)e=strchr(e+1,10);
  n=(size_t)(e-p);if(n>=sizeof now)n=sizeof now-1;memcpy(now,p,n);now[n]=0;break;}
 for(p=now;*p;p++)if((unsigned char)*p<32)now[p-now]=' ';
 if(!strcmp(now,last))return;
 strcpy(last,now);printf("display_wait_for=%s visible=",now);
 for(p=saved_state;(p=strstr(p,"Displayable id: "));){unsigned id;const char *next=strstr(p+16,"Displayable id: "),*hid=strstr(p,"Not visible");
  if(sscanf(p+16,"%u",&id)==1&&!(hid&&(!next||hid<next)))printf("%u,",id);
  p+=16;}
 puts("");
}
/* 0 open, 2 Audi's screen is in use: nothing was touched, ask again later. Other values: failed */
static int stream_open(void *unused,unsigned width,unsigned height) {
 char *display;const char *line,*f,*b,*limit;uint32_t observed;int i;
 struct {uint32_t v[5],guard;} req={{TEST_ID,800,480,2,0},UINT32_C(0xa55a5aa5)};
 union {uint32_t align;unsigned char b[128];} info;
 static char during[32768];(void)unused;
 if(!good_size(width,height))return display_error("dimensions",0);
 if(fingerprint())return display_error("manager",0);
 if(snapshot(saved_state,sizeof(saved_state)))return display_error("snapshot",0);
 if(strstr(saved_state,"Displayable id: 5066057\n"))return display_error("already_registered",0);
 display=strstr(saved_state,"The displays are not locked");if(!display)return display_error("locked",0);
 if(foreground(display,&observed))return display_error("foreground_layout",0);
 if(layers_clear(display)){busy_note(display);return 2;}
 {/* MMI_BUSY_TEST (desk only): the first so many seconds count as "in use" */
  const char *b=getenv("MMI_BUSY_TEST");static uint64_t from;if(b){if(!from)from=now_ns();if(now_ns()-from<(uint64_t)atoi(b)*1000000000u)return 2;}}
 if(observed!=ORIGINAL_DISPLAY)return display_error("foreground_busy",0);
 if(video_layer){req.v[1]=800;req.v[2]=480;req.v[3]=0x101;}
 original_id=observed;
 if(cleanup_result||guard_armed)return display_error("guard_state",0);
 if(notify_guard(video_layer?'V':'S'))return -1;
 i=control(UINT32_C(0xc0140500),req.v,20);
 if(i)return display_error("register",i);
 if(!req.v[4])return display_error("registration_response",0);
 registered=1;
 if(req.guard!=UINT32_C(0xa55a5aa5)||snapshot(during,sizeof(during)))return display_error("registered_snapshot",0);
 line=strstr(during,"Displayable id: 5066057\n");if(!line)return display_error("registration_missing",0);
 if(video_layer){
  uint32_t current;
  if(!guard_alive()||foreground(during,&current)||current!=original_id)return display_error("video_foreground",0);
  g.shown=1;g.started=now_ns();return show_one(TEST_ID);
 }
 limit=strstr(line+1,"Displayable id:");
 f=strstr(line,"Front surface uid:");b=strstr(line,"Back surface uid:");if(!f||!b)return display_error("surface_missing",0);
 if(limit&&(f>=limit||b>=limit))return display_error("surface_boundary",0);
 f=strstr(f,"sid:");b=strstr(b,"sid:");if(!f||!b||(limit&&(f>=limit||b>=limit))||sscanf(f,"sid: %d",&g.sid[0])!=1||sscanf(b,"sid: %d",&g.sid[1])!=1||g.sid[0]<0||g.sid[1]<0||g.sid[0]==g.sid[1])return display_error("surface_ids",0);
 g.rgba=memalign(32,720*72*4);if(!g.rgba)return display_error("rgba_memory",0);holds[0]=holds[1]=0;
 g.lib=dlopen("/usr/lib/libgf.so.1",RTLD_NOW|RTLD_LOCAL);if(!g.lib)return display_error("libgf",0);
#define FN(var,name) do {void *sym=dlsym(g.lib,name);if(sizeof(g.var)!=sizeof(sym))return display_error("symbol_size",0);memcpy(&g.var,&sym,sizeof(g.var));if(!g.var)return display_error(name,0);} while(0)
 FN(dev_attach,"gf_dev_attach");FN(dev_detach,"gf_dev_detach");FN(surface_attach,"gf_surface_attach_by_sid");FN(surface_free,"gf_surface_free");FN(surface_info,"gf_surface_get_info");FN(context_create,"gf_context_create");FN(context_free,"gf_context_free");FN(context_surface,"gf_context_set_surface");FN(begin,"gf_draw_begin");FN(end,"gf_draw_end");FN(finish,"gf_draw_finish");FN(image,"gf_draw_image");
#undef FN
 memset(info.b,0xa5,sizeof(info.b));i=g.dev_attach(&g.dev,"10de,0187,0",info.b);if(i||!g.dev)return display_error("dev_attach",i);
 for(i=36;i<128;i++)if(info.b[i]!=0xa5)return display_error("dev_guard",0);
 choose_scale();puts("display_open=gf_ready");g.started=now_ns();return g.started?0:display_error("clock",0);
}
static int behind;
/* Drawing on its own thread, so sound and USB do not wait for the screen.
 * The caller copies its picture and goes on; the thread draws the newest one
 * and pictures that came too late are dropped. The first picture (which takes
 * the screen over) is always drawn by the caller. MMI_DRAW_THREAD=0 turns this off.
 * "held_screen" is held while drawing, "lock" only for moments. */
static struct {
 pthread_t id;int running,quit,failed,fresh,phone;uint64_t queued;unsigned dropped,width,height;
 unsigned char *next,*now;pthread_mutex_t lock,held_screen;pthread_cond_t wake;
 /* FFmpeg is built without thread support. Only the producer calls FFmpeg.
    The worker swaps the two pins under lock and only reads the pixels. */
 AVBufferRef *next_pin,*now_pin;struct cp_h264_picture next_p,now_p;
 int pin_enabled;
 unsigned pinned,copied;
 uint64_t handoff_ns;
} dt={.lock=PTHREAD_MUTEX_INITIALIZER,.held_screen=PTHREAD_MUTEX_INITIALIZER,.wake=PTHREAD_COND_INITIALIZER};
static void *draw_loop(void *v){
 (void)v;
 /* the library wants every thread that draws to say so; the first one did with gf_dev_attach */
 {int (*reg)(void *)=NULL;void *s=dlsym(g.lib,"gf_dev_register_thread");int rc=-1;memcpy(&reg,&s,sizeof reg);if(reg)rc=reg(g.dev);printf("draw_thread_registered=%d\n",reg?rc:-2);}
 for(;;){
  struct cp_h264_picture p;unsigned char *x;int bad=0,again=0;static int tries;
  pthread_mutex_lock(&dt.lock);
  /* the phone may send nothing while the bar has to come or go: then the last picture is drawn once more */
  while(!dt.fresh&&!dt.quit&&!(again=!behind&&dt.now_p.width&&vol_wants())){
   if(vol_on){struct timespec e;clock_gettime(CLOCK_REALTIME,&e);e.tv_nsec+=100000000L;if(e.tv_nsec>=1000000000L){e.tv_nsec-=1000000000L;e.tv_sec++;}pthread_cond_timedwait(&dt.wake,&dt.lock,&e);}
   else pthread_cond_wait(&dt.wake,&dt.lock);
  }
  if(dt.quit){pthread_mutex_unlock(&dt.lock);return NULL;}
  if(again&&!dt.fresh){
   p=dt.now_p;p.buffer=NULL;p.phone=0;if(!dt.now_pin)p.i420=dt.now;
   pthread_mutex_unlock(&dt.lock);pthread_mutex_lock(&dt.held_screen);
   if(!behind)bad=frame(NULL,&p);
   if(vol_wants()&&++tries>20)vol_off=1;else if(!vol_wants())tries=0; /* never draw on and on for a bar that does not come */
   pthread_mutex_unlock(&dt.held_screen);
   if(bad){pthread_mutex_lock(&dt.lock);dt.failed=1;pthread_mutex_unlock(&dt.lock);}
   continue;
  }
  x=dt.now;dt.now=dt.next;dt.next=x;dt.fresh=0;
  { AVBufferRef *old=dt.now_pin;dt.now_pin=dt.next_pin;dt.next_pin=old; }
  dt.now_p=dt.next_p;p=dt.now_p;p.buffer=NULL;
  if(!dt.now_pin)p.i420=dt.now; /* a copy, without gaps */
  {unsigned q=(unsigned)((now_ns()-dt.queued)/1000000);if(q>seen.queue_ms)SET(seen.queue_ms,q);}
  pthread_mutex_unlock(&dt.lock);
  pthread_mutex_lock(&dt.held_screen);
  if(!behind)bad=frame(NULL,&p);
  pthread_mutex_unlock(&dt.held_screen);
  if(bad){pthread_mutex_lock(&dt.lock);dt.failed=1;pthread_mutex_unlock(&dt.lock);}
 }
}
static void draw_start(void){
 static int asked,off;
 if(!asked){const char *e=getenv("MMI_DRAW_THREAD");asked=1;off=e&&!strcmp(e,"0");printf("draw_thread=%s\n",off?"off":"on");}
 if(off||dt.running)return;
 dt.quit=dt.failed=dt.fresh=0;dt.dropped=0;dt.now_p.width=0;
 { const char *pin=getenv("MMI_FRAME_REF");dt.pin_enabled=pin&&!strcmp(pin,"1"); }
 dt.pinned=dt.copied=0;dt.handoff_ns=0;
 if(!dt.next)dt.next=malloc(800*480*3/2);
 if(!dt.now)dt.now=malloc(800*480*3/2);
 if(!dt.next||!dt.now||pthread_create(&dt.id,NULL,draw_loop,NULL)){off=1;puts("draw_thread=not_started");return;}
 dt.running=1;swap_start();
}
static void draw_stop(void){
 if(!dt.running)return;
 pthread_mutex_lock(&dt.lock);dt.quit=1;pthread_cond_signal(&dt.wake);pthread_mutex_unlock(&dt.lock);
 pthread_join(dt.id,NULL);dt.running=0;swap_stop();
 av_buffer_unref(&dt.next_pin);av_buffer_unref(&dt.now_pin);
 printf("draw_handoff pin_enabled=%d pinned=%u copied=%u total_us=%llu\n",
        dt.pin_enabled,dt.pinned,dt.copied,(unsigned long long)(dt.handoff_ns/1000));
 printf("draw_thread=ended dropped=%u unchanged=%u blocks_compared=%u rectangles=%u\n",dt.dropped,same_pictures,looked,rects);
}
int mmi_gf_stream_hide(void){
 static char state[32768];uint32_t current=0;
 if(!registered||video_layer||!g.shown)return -1;
 /* a picture still waiting must not be drawn when we come back */
 pthread_mutex_lock(&dt.lock);dt.fresh=0;pthread_mutex_unlock(&dt.lock);
 pthread_mutex_lock(&dt.held_screen);swap_wait();behind=1;seen.shown_at=0;pthread_mutex_unlock(&dt.held_screen);
 if(snapshot(state,sizeof state)||foreground(state,&current))return -1;
 if(current==TEST_ID)return show_one(original_id)?-1:0;
 return 0;
}
int mmi_gf_stream_show(void){
 static char state[32768];uint32_t current=0;
 if(!registered||video_layer||!g.shown)return -1;
 if(snapshot(state,sizeof state)||foreground(state,&current))return -1;
 if(current!=TEST_ID){
  /* the same proof as before the first picture, all from this one snapshot: with anything
     else on the display, or in doubt, Audi's screen stays in front */
  const char *d=strstr(state,"The displays are not locked");
  if(current!=original_id||!d||!strstr(state,"Displayable id: 5066057\n")||layers_clear(d)||!guard_alive())return 1;
  if(show_one(TEST_ID))return -1;
 }
 /* nothing was drawn meanwhile: both buffers are drawn in full next */
 pthread_mutex_lock(&dt.held_screen);behind=0;holds[0]=holds[1]=0;master_all=1;pthread_mutex_unlock(&dt.held_screen);return 0;
}
static int stream_picture(void *unused,const struct cp_h264_picture *p) {
 uint64_t now=now_ns();if(!now||now<g.started||(!continuous&&now-g.started>=UINT64_C(5000000000)))return -1;
 if(p->phone)++seen.in;
 if(behind){if(p->phone)++seen.hidden;return 0;}
 if(g.shown&&!guard_alive())return -1;
 if(g.shown&&GET(ready_flag)&&p->visible_width==p->width&&p->visible_height==p->height&&!p->left&&!p->top&&good_size(p->width,p->height)){
  draw_start();
  if(dt.running){
   int bad;
   pthread_mutex_lock(&dt.lock);bad=dt.failed;
   if(!bad){
    if(dt.fresh){++dt.dropped;if(dt.phone)++seen.replaced;}
    /* The previous next slot was either never displayed or has already
       finished drawing. The worker cannot touch it until the next swap. */
    av_buffer_unref(&dt.next_pin);
    if(dt.pin_enabled&&p->phone&&p->buffer&&(p->buffer->data==p->i420||(p->ids_width&&p->i420>p->buffer->data&&p->i420<p->buffer->data+p->buffer->size))&&
       p->buffer->size>=(size_t)p->width*p->height*3/2)
     dt.next_pin=av_buffer_ref(p->buffer);
    if(dt.next_pin)dt.pinned++;
    else{cp_h264_flatten(p,dt.next);dt.copied++;}
    dt.next_p=*p;if(!dt.next_pin){dt.next_p.stride=0;dt.next_p.ids=NULL;dt.next_p.i420=NULL;}
    dt.width=p->width;dt.height=p->height;dt.phone=p->phone;dt.queued=now_ns();dt.fresh=1;dt.handoff_ns+=dt.queued-now;
    pthread_cond_signal(&dt.wake);
   }
   pthread_mutex_unlock(&dt.lock);return bad?-1:0;
  }
 }
 return frame(unused,p);
}
static void stream_close(void *unused) {
 static char after[32768];uint32_t id=TEST_ID,current=0,expected=original_id;int i,restore=0,unregister=0;char *a,*b;(void)unused;
 draw_stop();
 if(g.shown){
  if(snapshot(after,sizeof after)||foreground(after,&current))restore=-1;
  else if(current==TEST_ID){if(vcap_on&&capture(0))restore=-1;if(show_one(original_id))restore=-1;}
  else expected=current;
 }
 copy_close();
 for(i=0;i<2;i++){if(g.ctx[i]&&g.context_free)g.context_free(g.ctx[i]);if(g.surface[i]&&g.surface_free)g.surface_free(g.surface[i]);}
 if(g.sc&&g.context_free)g.context_free(g.sc);
 vol_close();direct_end();
 if(g.src&&g.surface_free)g.surface_free(g.src);
 if(g.dev&&g.dev_detach)g.dev_detach(g.dev);if(g.lib)dlclose(g.lib);free(g.rgba);
 if(registered){unregister=control(UINT32_C(0x80040501),&id,4);a=strstr(saved_state,"The displays are not locked");
  if(snapshot(after,sizeof(after))||(b=strstr(after,"The displays are not locked"))==NULL||!a||
     (continuous?(foreground(after,&current)||current!=expected):strcmp(a,b))||strstr(after,"Displayable id: 5066057\n"))cleanup_result=-1;
 }
 if(restore||unregister)cleanup_result=-1;
 if(guard_armed&&!cleanup_result&&notify_guard('D'))cleanup_result=-1;
 printf("stream_display_close restore_rc=%d unregister_rc=%d cleanup_verified=%u\n",restore,unregister,cleanup_result==0);
 memset(&g,0,sizeof(g));SET(ready_flag,0);seen.shown_at=0;kept_w=0;master_all=0;registered=0;holds[0]=holds[1]=0;behind=0;
}
int mmi_gf_stream_shot(const char *path){
 char part[200];FILE *f;int bad=1;
 if(strlen(path)>190)return -1;
 sprintf(part,"%s.part",path);
 pthread_mutex_lock(&dt.held_screen);
 if(kept&&kept_w&&(f=fopen(part,"wb"))){
  size_t n=kept_w*kept_h*3/2;
  bad=fprintf(f,"%u %u\n",kept_w,kept_h)<0||fwrite(kept,1,n,f)!=n;
  if(fclose(f))bad=1;
 }
 pthread_mutex_unlock(&dt.held_screen);
 return bad||rename(part,path)?-1:0;
}
/* Only a proxy for the delay: the next swap after an order may show a picture that was
 * already on its way, and says nothing about what changed in it. */
void mmi_gf_stream_volume(int level){
 unsigned n=(unsigned)(now_ns()/1000000)+700;if(level<0||level>255)return;
 __atomic_store_n(&vol_ask,(unsigned)level+1,__ATOMIC_RELEASE);__atomic_store_n(&vol_end,n?n:1,__ATOMIC_RELEASE);
 if(dt.running){pthread_mutex_lock(&dt.lock);pthread_cond_signal(&dt.wake);pthread_mutex_unlock(&dt.lock);}
}
void mmi_gf_stream_pressed(void){unsigned m=(unsigned)(now_ns()/1000000);seen.presses++;if(!GET(pressed_at))SET(pressed_at,m?m:1);}
/* Processor time, as the kernel counts it: the other times in the log go on while a thread waits, or while another one has the
 * processor; these do not. main: the thread that reads the phone and decodes. draw: the drawing thread. others: sound, USB and so on,
 * in this program. idle: nobody in the whole MMI had anything to do. What is left went to the MMI's own programs. -1: not known */
static int ran(int which,pid_t pid,int tid,unsigned *all){          /* ms since the last call; all: in total */
 static uint64_t was[4];static int had[4];uint64_t v=0;int id=ClockId(pid,tid),d;
 if(id==-1||ClockTime(id,NULL,&v)==-1){had[which]=0;return -1;}
 d=had[which]==id&&v>=was[which]?(int)((v-was[which])/1000000):-1;was[which]=v;had[which]=id;if(all)*all=(unsigned)(v/1000000);return d;
}
static void processor(void){
 static uint64_t then;uint64_t n=now_ns();unsigned ms=then?(unsigned)((n-then)/1000000):0,all=0;
 int m=ran(0,0,pthread_self(),NULL),d=dt.running?ran(1,0,dt.id,NULL):-1,p=ran(2,0,0,&all),i=ran(3,1,1,NULL);
 then=n;if(!ms||p<0)return;
 printf("processor ms=%u main=%d draw=%d others=%d idle=%d mmi=%d program_total=%u\n",ms,m,d,m<0?-1:p-m-(d>0?d:0),i,i<0?-1:(int)ms-p-i,all);
}
/* times are read without a lock: each is one processor word or only roughly right, enough for a log */
void mmi_gf_stream_health(unsigned ms){
 static unsigned in,replaced,same,hidden,shown,blits_was;static uint64_t convert,upload_was,blit;
 unsigned n=GET(seen.shown),k=GET(seen.same),c=(unsigned)((g.convert_ns-convert)/1000000),u=(unsigned)((g.upload_ns-upload_was)/1000000),b=(unsigned)((blit_ns-blit)/1000000);
 if(!seen.in||!ms)return;
 {unsigned q=GET(pressed_at);if(q&&(unsigned)(now_ns()/1000000)-q>1000){SET(pressed_at,0);seen.unanswered++;}}
 if(g.convert_ns<convert||g.upload_ns<upload_was||blit_ns<blit||blits<blits_was)c=u=b=0;
 printf("screen_rate=%u.%u ms=%u in=%u shown=%u same=%u replaced=%u hidden=%u queue_max_ms=%u gap_max_ms=%u press_to_next_swap_max_ms=%u presses=%u unanswered_1s=%u convert_ms=%u upload_ms=%u blit_ms=%u\n",
  (n-shown)*1000/ms,(n-shown)*10000/ms%10,ms,seen.in-in,n-shown,k-same,seen.replaced-replaced,seen.hidden-hidden,GET(seen.queue_ms),GET(seen.gap_ms),GET(seen.press_ms),seen.presses,seen.unanswered,c,u,b);
 processor();
 in=seen.in;replaced=seen.replaced;hidden=seen.hidden;same=k;shown=n;convert=g.convert_ns;upload_was=g.upload_ns;blit=blit_ns;blits_was=blits;
 SET(seen.queue_ms,0);SET(seen.gap_ms,0);SET(seen.press_ms,0);seen.presses=seen.unanswered=0;
}
int mmi_panel_owned(void){
 static char state[32768];uint32_t current;
 return registered&&g.shown&&(video_layer||GET(ready_flag))&&guard_alive()&&
  !snapshot(state,sizeof state)&&strstr(state,"The displays are not locked")&&
  !foreground(state,&current)&&current==TEST_ID;
}
int mmi_vcap_owned(void){
 static char state[32768];uint32_t current;
 return video_layer&&registered&&!snapshot(state,sizeof state)&&strstr(state,"The displays are not locked")&&
  !foreground(state,&current)&&current==TEST_ID;
}
int mmi_vcap_enable(void){
 if(!mmi_vcap_owned())return -1;
 vcap_on=1;return capture(1);
}
int mmi_vcap_close(void){
 if(video_layer)stream_close(NULL);
 video_layer=vcap_on=0;return cleanup_result;
}
int mmi_vcap_open(void){
 if(registered||g.lib||cleanup_result)return -1;
 video_layer=1;
 if(stream_open(NULL,720,432)){mmi_vcap_close();return -1;}
 return 0;
}
int mmi_gf_stream_output(long pid,struct mmi_video_output *output,int keep_running) {
 if(!output||pid<2||registered||g.lib)return -1;
 manager_pid=pid;continuous=keep_running;output->context=NULL;output->open=stream_open;output->picture=stream_picture;output->close=stream_close;return 0;
}
int mmi_gf_stream_cleanup_result(void){finish_guard();return cleanup_result;}
int mmi_gf_vcap_active(void){return video_layer&&vcap_on&&registered;}
int mmi_gf_stream_expired(void){uint64_t now;if(!g.started||continuous)return 0;now=now_ns();return !now||now<g.started||now-g.started>=UINT64_C(5000000000);}
