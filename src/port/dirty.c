/* SPDX-License-Identifier: GPL-3.0-only
 * Find the changed parts of a picture, so only those are written to the
 * screen: a whole 800x480 write takes about 180 ms on the MMI. */
#include "dirty.h"
#include <string.h>
#define STEP 16u
#define MOST 64u
#define BLOCKS 20u
static unsigned tol;
void mmi_dirty_tolerance(unsigned levels){tol=levels>8?8:levels;}
/* 1 when any of n samples differs by more than the tolerance. Four samples at a
 * time: most of a picture is the same as before, and calling memcmp for every
 * word took longer than comparing it. */
typedef unsigned int __attribute__((may_alias)) word;
static int far(const unsigned char *a,const unsigned char *b,unsigned n){
 unsigned i=0,k;
 if(!(((unsigned long)a|(unsigned long)b)&3)){
  for(;i+16<=n;i+=16){
   const word *p=(const word*)(const void*)(a+i),*q=(const word*)(const void*)(b+i);
   if(!((p[0]^q[0])|(p[1]^q[1])|(p[2]^q[2])|(p[3]^q[3])))continue;
   for(k=i;k<i+16;k++){int d=(int)a[k]-(int)b[k];if(d<0)d=-d;if((unsigned)d>tol)return 1;}
  }
 }
 for(;i<n;i++){int d=(int)a[i]-(int)b[i];if(d<0)d=-d;if((unsigned)d>tol)return 1;}
 return 0;
}
int mmi_dirty_block(const unsigned char *a,unsigned as,const unsigned char *b,unsigned bs,unsigned size){
 unsigned y;for(y=0;y<size;y++)if(far(a+y*as,b+y*bs,size))return 1;return 0;
}
static int differ(const unsigned char *n,const unsigned char *o,unsigned w,unsigned h,unsigned y,unsigned rows){
 unsigned area=w*h,c=w/2;
 return far(n+y*w,o+y*w,rows*w)||
  far(n+area+(y/2)*c,o+area+(y/2)*c,(rows/2)*c)||
  far(n+area+area/4+(y/2)*c,o+area+area/4+(y/2)*c,(rows/2)*c);
}
void mmi_dirty_keep(unsigned char *o,const unsigned char *n,unsigned w,unsigned h,const struct mmi_dirty_run *run){
 unsigned area=w*h,c=w/2,r;
 for(r=run->y;r<run->y+run->rows;r++){
  memcpy(o+r*w+run->x,n+r*w+run->x,run->width);
  if(!(r&1)){
   memcpy(o+area+(r/2)*c+run->x/2,n+area+(r/2)*c+run->x/2,run->width/2);
   memcpy(o+area+area/4+(r/2)*c+run->x/2,n+area+area/4+(r/2)*c+run->x/2,run->width/2);
  }
 }
}
/* leftmost and rightmost changed column block of these rows */
static void span(const unsigned char *n,const unsigned char *o,unsigned w,unsigned h,unsigned y,unsigned rows,unsigned *x0,unsigned *x1){
 unsigned area=w*h,c=w/2,bw=w/BLOCKS,bc=c/BLOCKS,r,b,lo=BLOCKS,hi=0;
 for(r=y;r<y+rows;r++){
  const unsigned char *ln=n+r*w,*lo_=o+r*w;
  const unsigned char *un=n+area+(r/2)*c,*uo=o+area+(r/2)*c,*vn=un+area/4,*vo=uo+area/4;
  for(b=0;b<BLOCKS;b++){
   if(lo<=hi&&b>=lo&&b<=hi)continue;
   if(far(ln+b*bw,lo_+b*bw,bw)||(!(r&1)&&(far(un+b*bc,uo+b*bc,bc)||far(vn+b*bc,vo+b*bc,bc)))){
    if(b<lo)lo=b;if(b>hi)hi=b;
   }
  }
  if(lo==0&&hi==BLOCKS-1)break;
 }
 if(lo>hi){lo=0;hi=BLOCKS-1;}
 *x0=lo*bw;*x1=(hi+1)*bw;
}
int mmi_dirty_next(const unsigned char *n,const unsigned char *o,unsigned w,unsigned h,unsigned *at,struct mmi_dirty_run *run){
 unsigned y,start=0,rows=0,x1=0;
 if(!n||!o||!at||!run||!w||!h)return 0;
 if(w%(2*BLOCKS)||h%STEP||*at%STEP){
  /* a size this check cannot divide: everything counts as changed */
  if(*at>=h)return 0;
  run->x=0;run->width=w;run->y=*at;run->rows=h-*at<MOST?h-*at:MOST;*at+=run->rows;return 1;
 }
 for(y=*at;y<h;y+=STEP){
  if(differ(n,o,w,h,y,STEP)){
   if(!rows)start=y;
   rows+=STEP;
   if(rows==MOST){y+=STEP;break;}
  }else if(rows){y+=STEP;break;}
 }
 *at=y;if(!rows)return 0;
 run->y=start;run->rows=rows;span(n,o,w,h,start,rows,&run->x,&x1);run->width=x1-run->x;
 return 1;
}
