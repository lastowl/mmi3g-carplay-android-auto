/* SPDX-License-Identifier: GPL-3.0-or-later. See aa_sound.h */
#include "aa_sound.h"
#include <string.h>
static int16_t le(const uint8_t *b){return (int16_t)(b[0]|b[1]<<8);}
static void push(struct aa_sound *a,int w,int l,int r){
 unsigned at;
 if(a->s[w].count==AA_RING){a->s[w].head=(a->s[w].head+1)%AA_RING;a->s[w].count--;a->dropped++;} /* too late anyway: the oldest goes */
 at=(a->s[w].head+a->s[w].count++)%AA_RING;a->s[w].f[at][0]=(int16_t)l;a->s[w].f[at][1]=(int16_t)r;
}
void aa_sound_put(struct aa_sound *a,int w,const uint8_t *b,size_t n){
 size_t i;
 if(w<0||w>2)return;
 if(!w){for(i=0;i+4<=n;i+=4)push(a,0,le(b+i),le(b+i+2));return;}
 for(i=0;i+2<=n;i+=2){ /* 16 kHz to 48: straight lines between the samples */
  int v=le(b+i),was=v,k;
  if(a->s[w].count)was=a->s[w].f[(a->s[w].head+a->s[w].count-1)%AA_RING][0];
  for(k=1;k<=3;k++){int x=was+(v-was)*k/3;push(a,w,x,x);}
 }
}
void aa_sound_state(struct aa_sound *a,int w,int on){if(w>=0&&w<3)a->s[w].on=on;}
int aa_sound_take(struct aa_sound *a,int16_t *out,unsigned n){
 int w,any=0;unsigned i;
 for(w=0;w<3;w++)if(a->s[w].count>=n||(!a->s[w].on&&a->s[w].count))any=1;
 if(!any)return 0;
 memset(out,0,n*4);
 for(w=0;w<3;w++){
  unsigned k=a->s[w].count;
  if(k>n)k=n;else if(k<n&&a->s[w].on)continue;
  for(i=0;i<k;i++){int c;const int16_t *f=a->s[w].f[(a->s[w].head+i)%AA_RING];
   for(c=0;c<2;c++){int v=out[2*i+c]+f[c];out[2*i+c]=(int16_t)(v>32767?32767:v<-32768?-32768:v);}}
  a->s[w].head=(a->s[w].head+k)%AA_RING;a->s[w].count-=k;
 }
 return 1;
}
unsigned aa_sound_waiting(const struct aa_sound *a){unsigned w,m=0;for(w=0;w<3;w++)if(a->s[w].count>m)m=a->s[w].count;return m;}
void aa_sound_trim(struct aa_sound *a,unsigned keep){int w;for(w=0;w<3;w++)if(a->s[w].count>keep){unsigned x=a->s[w].count-keep;a->s[w].head=(a->s[w].head+x)%AA_RING;a->s[w].count=keep;a->dropped+=x;}}
void aa_sound_clear(struct aa_sound *a){int w;for(w=0;w<3;w++)a->s[w].count=0;}
