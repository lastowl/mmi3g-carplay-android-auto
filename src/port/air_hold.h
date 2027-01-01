/* SPDX-License-Identifier: GPL-3.0-or-later
 * Sound over the air comes in packs, with pauses between them.
 * 1. It starts once a reserve is there (air_may_play), or after `most` ms: a short sound is played too.
 * 2. When our store is empty, silence goes in only when Audi's player is about to run out, and only as much as its read lacks
 *    (air_quiet). In the car it reads 64 KB (0.37 s) at a time, whole reads only, and has one of them in hand
 *    (29 Dec logs: 131028 bytes read at 359 ms played). A read that waits 2 s ends the playback. */
#ifndef MMI_AIR_HOLD_H
#define MMI_AIR_HOLD_H
#include <stdint.h>
struct air_hold {int playing;uint64_t since;};
static inline int air_may_play(struct air_hold *h,unsigned waiting_ms,unsigned first_ms,unsigned most,uint64_t now){
 if(h->playing)return 1;
 if(!waiting_ms){h->since=0;return 0;}
 if(!h->since)h->since=now?now:1;
 if(waiting_ms<first_ms&&now-h->since<most)return 0;
 h->playing=1;h->since=0;return 1;}
/* bytes of silence to put in now. given: bytes in so far; want: where the player's waiting read ends (0: none waits);
 * waited: for how long; played, age: its last word on the play position, and how old that is; all times in ms */
static inline unsigned air_quiet(unsigned given,unsigned want,unsigned waited,unsigned rate,unsigned played,unsigned age){
 unsigned have,ms;
 if(want<=given)return 0;
 if(waited<1400){
  if(!played)return 0;                     /* not begun: it may wait for its first reads */
  have=(unsigned)((uint64_t)given*250/rate);   /* four bytes a sample */
  ms=played+(age>400?400:age);             /* told every 250 ms */
  if(have>ms+120)return 0;
 }
 return (want-given+3)&~3u;}
#endif
