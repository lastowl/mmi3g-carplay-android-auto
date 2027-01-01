/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_NCM_NOTICE_H
#define MMI_NCM_NOTICE_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
struct notice_state {
 unsigned connected,down,up,seen,ignored,have;
 unsigned char held[64];
};
static unsigned notice_u32(const unsigned char *p){
 return (unsigned)p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24);
}
/* Connected is enough. An iPhone names its data interface (4) in these notices, not the control interface (3)
 * the standard asks for: until 31 Dec 2026 they were all ignored, and every start waited the full 3 s. The
 * notice alone does not mean the phone talks yet: notice_wait goes on listening a little (31 Dec, iphfast1 and 2). */
static int notice_ready(const struct notice_state *s){
 return s->connected!=0;
}
/* One notice can span several 16-byte interrupt packets, and a phone may send
 * notices this program has no use for. Rebuild whole messages, skip what is
 * unknown or damaged, and never treat either as a reason to give up. */
static int notice_feed(struct notice_state *s,const unsigned char *p,size_t n){
 unsigned len,total;
 if(!n || n>16)return -1;
 if(s->have+n>sizeof s->held){s->have=0;s->ignored++;}
 memcpy(s->held+s->have,p,n);s->have+=(unsigned)n;
 while(s->have){
  const unsigned char *h=s->held;
  if(h[0]!=0xa1){s->have=0;s->ignored++;break;}
  if(s->have<8){if(n<16){s->have=0;s->ignored++;}break;}
  len=h[6]+256u*h[7];total=8+len;
  if(total>sizeof s->held){s->have=0;s->ignored++;break;}
  if(s->have<total)break;
  if((h[4]!=3 && h[4]!=4) || h[5])s->ignored++;
  else if(h[1]==0 && !len && h[2]<=1 && !h[3]){
   s->connected=h[2];s->seen++;
   if(!s->connected)s->down=s->up=0;
  }else if(h[1]==0x2a && len==8 && !h[2] && !h[3]){
   s->down=notice_u32(h+8);s->up=notice_u32(h+12);s->seen++;
  }else s->ignored++;
  s->have-=total;memmove(s->held,s->held+total,s->have);
 }
 return notice_ready(s);
}
#endif
