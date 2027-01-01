/* SPDX-License-Identifier: GPL-3.0-or-later. See car_gps.h.
 * Message and parameter numbers: carplayd (public domain) and LIVI agree on them; facts only, no code taken. */
#include "car_gps.h"
#include "protocol/iap2_csm.h"
#include <string.h>
enum {START=0xfffa,DATA=0xfffb,STOP=0xfffc};
static uint32_t ms32(const uint8_t *p,size_t n){return n==4?(uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3]:0;}
size_t gps_carplay_offer(uint8_t *b,size_t room){
 static const uint8_t id[2]={0,0};static const char name[]="Car position";size_t n=0,k;
#define ADD(i,p,l) do{if(!b||!(k=mmi_csm_param_encode(b+n,room-n,i,p,l)))return 0;n+=k;}while(0)
 ADD(0,id,2);ADD(1,(const uint8_t *)name,sizeof name);
 ADD(17,NULL,0);ADD(18,NULL,0); /* we can write GPGGA and GPRMC */
#undef ADD
 return n;
}
int gps_carplay_message(struct gps_carplay *s,uint16_t id,const uint8_t *b,size_t n){
 struct gps_carplay w;const uint8_t *v;size_t at=0,k;uint16_t p;int r;
 if(id!=START&&id!=STOP)return 0;
 memset(&w,0,sizeof w);
 if(id==START){
  while((r=mmi_csm_param_next(b,n,&at,&p,&v,&k))>0){
   if(p==1)w.gga=1;else if(p==2)w.rmc=1;
   else if(p==0x8001)w.gga_every=ms32(v,k);else if(p==0x8002)w.rmc_every=ms32(v,k);
  }
  if(r<0)memset(&w,0,sizeof w);
 }
 *s=w;return 1;
}
void gps_carplay_fix(struct gps_carplay *s,const struct gps_fix *f,unsigned number,uint64_t now){
 if((!s->gga&&!s->rmc)||number==s->number||!f->good)return;
 s->number=number;s->fix=*f; /* a fix that could not go out yet is replaced, never queued */
 /* 100 ms of slack: a record each second must not become one every two */
 if(s->gga&&(!s->gga_at||now-s->gga_at+100>=s->gga_every)){s->gga_due=1;s->gga_at=now;}
 if(s->rmc&&(!s->rmc_at||now-s->rmc_at+100>=s->rmc_every)){s->rmc_due=1;s->rmc_at=now;}
}
size_t gps_carplay_next(struct gps_carplay *s,uint8_t *b,size_t room){
 char t[128];uint8_t v[140];size_t n;
 for(;;){
  if(s->gga_due){s->sending=1;n=gps_gga(&s->fix,t,sizeof t);}
  else if(s->rmc_due){s->sending=2;n=gps_rmc(&s->fix,t,sizeof t);}
  else return 0;
  if(n)break;
  gps_carplay_sent(s); /* no usable time: nothing to say */
 }
 n=mmi_csm_param_encode(v,sizeof v,0,(const uint8_t *)t,n+1); /* with its closing zero, as every iAP2 text */
 return n?mmi_csm_encode(b,room,DATA,v,n):0;
}
void gps_carplay_sent(struct gps_carplay *s){if(s->sending==1)s->gga_due=0;else if(s->sending==2)s->rmc_due=0;s->sending=0;}
