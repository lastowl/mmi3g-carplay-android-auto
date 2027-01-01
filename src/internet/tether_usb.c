/* SPDX-License-Identifier: GPL-3.0-or-later. See tether_usb.h */
#include "tether_usb.h"
#include <string.h>
static unsigned le16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
int tether_find(const uint8_t *p,size_t n,struct tether_if *out){
 struct tether_if t;size_t i;int ncm_control=0,ncm_data=0,here=0,good=0;
 if(!p||!out||n<9||p[0]!=9||p[1]!=2||le16(p+2)!=n)return -1;
 memset(&t,0,sizeof t);
 for(i=9;i<n;i+=p[i]){
  const uint8_t *d=p+i;
  if(n-i<2||d[0]<2||d[0]>n-i)return -1;
  if(d[1]==4){
   if(d[0]<9)return -1;
   if(here&&t.in&&t.out)good=1;
   here=0;
   if(d[5]==2&&d[6]==0x0d)ncm_control=1;
   if(d[5]==0x0a&&d[4]>=2)ncm_data=1;
   /* the first setting that has endpoints; the setting without any means "off" */
   if(!good&&d[5]==0xff&&d[6]==0xfd&&d[7]==1&&d[4]>=2){here=1;t.in=t.out=0;t.number=d[2];t.alternate=d[3];}
  }else if(d[1]==5&&here){
   if(d[0]<7)return -1;
   if((d[3]&3)==2){if(d[2]&0x80){t.in=d[2];t.in_packet=le16(d+4)&0x7ff;}else{t.out=d[2];t.out_packet=le16(d+4)&0x7ff;}}
  }
 }
 if(here&&t.in&&t.out)good=1;
 if(!good||!ncm_control||!ncm_data||!t.in_packet||!t.out_packet)return -1;
 t.configuration=p[5];*out=t;return 0;
}
int tether_carrier(const uint8_t *p,size_t n){return p&&n&&(n==1?p[0]:p[1])==4;}
static int give(const uint8_t *p,size_t n,int (*frame)(void *,const uint8_t *,size_t),void *ctx){
 if(n<14||n>1514)return -1;
 return frame(ctx,p,n)?-1:0;
}
int tether_receive(const uint8_t *p,size_t n,int (*frame)(void *,const uint8_t *,size_t),void *ctx){
 size_t at,end;int count=0;
 if(!frame||(n&&!p))return -1;
 if(!n||(n==4&&!p[0]&&p[1]==1))return 0; /* empty or a control note: both normal */
 if(n<4||memcmp(p,"NCMH",4))return n>2&&!give(p+2,n-2,frame,ctx)?1:-1; /* two filler bytes, one frame */
 if(n<12||le16(p+4)!=12||le16(p+8)>n)return -1;
 at=le16(p+10);
 if(at<12||at>n||n-at<8||memcmp(p+at,"NCM0",4))return -1;
 end=le16(p+at+4);if(end<16||end>n-at)return -1;
 for(end+=at,at+=8;at+4<=end;at+=4){
  size_t from=le16(p+at),size=le16(p+at+2);
  if(!from||!size)return count;
  if(from<12||from>n||size>n-from||give(p+from,size,frame,ctx))return -1;
  count++;
 }
 return -1; /* the list must end with an empty entry */
}
