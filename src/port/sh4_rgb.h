/* SPDX-License-Identifier: GPL-3.0-only. Tables for sh4_rgb.S; at most one or two levels away from the exact BT.601 video-range result */
#ifndef SH4_RGB_H
#define SH4_RGB_H
#include <stdint.h>
struct sh4_rgb_tables{const void *uv,*grey;uint32_t neutral;};
void mmi_sh4_rgb(const unsigned char *,const unsigned char *,const unsigned char *,const unsigned char *,uint32_t *,uint32_t *,uint32_t *,const struct sh4_rgb_tables *);
void mmi_sh4_rgb_push(const unsigned char *,const unsigned char *,const unsigned char *,const unsigned char *,uint32_t *,uint32_t *,uint32_t *,const struct sh4_rgb_tables *);
void mmi_sh4_rgb16(const unsigned char *,const unsigned char *,const unsigned char *,const unsigned char *,uint16_t *,uint16_t *,uint16_t *,const struct sh4_rgb_tables *);
void mmi_sh4_rgb16_push(const unsigned char *,const unsigned char *,const unsigned char *,const unsigned char *,uint16_t *,uint16_t *,uint16_t *,const struct sh4_rgb_tables *);
#define SR_PAD 256
/* two sets: 0 = pixels from 16 to 235 (our own pages), 1 = from 0 to 255 (what an iPhone sends) */
static struct {uint32_t b[256+2*SR_PAD],g[256+2*SR_PAD],r[256+2*SR_PAD];int32_t uv[256][4];struct sh4_rgb_tables t;} sr_set[2] __attribute__((aligned(32))),sr_set16[2] __attribute__((aligned(32)));
static int sr_round(int a,int k){return a<0?-((-a*2+k)/(2*k)):(a*2+k)/(2*k);}
static const struct sh4_rgb_tables *sr_make(int full,int bits){
#define SR (bits==16?sr_set16:sr_set)
 int i,k=full?1000:298;full=!!full;
 if(SR[full].t.uv)return &SR[full].t;
 for(i=0;i<256+2*SR_PAD;i++){
  int c=full?i-SR_PAD:(298*(i-SR_PAD-16)+128)>>8;uint32_t v=(uint32_t)(c<0?0:c>255?255:c);
  /* 16 bits: the pixels come in as they are and 4 higher in turn; green keeps 6 bits, so its middle lies 2 lower */
  if(bits==16){SR[full].b[i]=v>>3;SR[full].g[i]=(v<2?0:(v-(v<254?2:0))>>2)<<5;SR[full].r[i]=v>>3<<11;}
  else{SR[full].b[i]=v;SR[full].g[i]=0xff000000u|v<<8;SR[full].r[i]=v<<16;}
 }
 /* u and v move the place in the table, in steps of y. They are read as signed bytes: entry 0 of the table is for -128 */
 for(i=0;i<256;i++){
  int s=(int)(signed char)i,d=i-128;int32_t *e=SR[full].uv[s+128];
  e[0]=(int32_t)(uintptr_t)(SR[full].b+SR_PAD+sr_round((full?1772:516)*d,k));
  e[1]=(int32_t)(uintptr_t)(SR[full].g+SR_PAD+sr_round(-(full?344:100)*d,k));
  e[2]=(int32_t)(uintptr_t)(SR[full].r+SR_PAD+sr_round((full?1402:409)*d,k));
  e[3]=4*sr_round(-(full?714:208)*d,k);
 }
 SR[full].t.uv=SR[full].uv[128];return &SR[full].t;
}
#undef SR
static const struct sh4_rgb_tables *sr_prepare(int full){return sr_make(full,32);}
#endif
