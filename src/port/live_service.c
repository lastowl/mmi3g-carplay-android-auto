/* SPDX-License-Identifier: GPL-3.0-only. Real IPv6 control/event/timing endpoints.
 * Wire timing reference: playport NtpClock.kt, commit 9a0882dd0ffe48e467b59d58b12d81391df55ade.
 * No test identity or simulated authorization is used here. */
#include "live_service.h"
#include "music.h"
#include "projection.h"
#include "lwip_channel.h"
#include "cp_control_cipher.h"
#include "cp_rtsp.h"
#include "lwip/udp.h"
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include "panel.h"
#include "gf_stream.h"
#include "video_route.h"
#include "movie.h"
#include "cp_h264.h"
struct mmi_live_service {
 unsigned keyframes;
 struct panel panel;
 struct mmi_music *music;
 struct netif *net;ip6_addr_t peer,local;struct mmi_receiver_session *receiver;
 struct mmi_lwip_channel *control,*event;struct udp_pcb *timing;
 struct cp_control_cipher *event_cipher;struct cp_rtsp *event_rtsp;
 uint64_t now,previous,last_timing,pending,offset;unsigned peer_timing;
 int closed,failed,initial;char device_id[18];unsigned control_rx,control_tx,event_rx,timing_sent,timing_reply,timing_in,timing_dropped;uint64_t started;
};
static uint64_t get64(const unsigned char *p){unsigned i;uint64_t v=0;for(i=0;i<8;i++)v=(v<<8)|p[i];return v;}
static void put64(unsigned char *p,uint64_t v){unsigned i;for(i=0;i<8;i++){p[7-i]=(unsigned char)v;v>>=8;}}
static uint64_t timestamp(struct mmi_live_service *s){return ((s->now/1000)<<32)+((s->now%1000)<<32)/1000+s->offset;}
static int send_udp(struct mmi_live_service *s,const unsigned char *b){
 struct pbuf *p;ip_addr_t peer;err_t e;p=pbuf_alloc(PBUF_TRANSPORT,32,PBUF_RAM);if(!p)return -1;
 if(pbuf_take(p,b,32)!=ERR_OK){pbuf_free(p);return -1;}
 ip_addr_copy_from_ip6(peer,s->peer);e=udp_sendto_if(s->timing,p,&peer,(u16_t)s->peer_timing,s->net);pbuf_free(p);return e==ERR_OK?0:-1;
}
static unsigned clock_late,clock_ok,clock_other,clock_ms;extern void mmi_video_arrivals(void);
static void timing_received(void *v,struct udp_pcb *pcb,struct pbuf *p,const ip_addr_t *a,u16_t port){
 struct mmi_live_service *s=v;unsigned char b[32],r[32];uint64_t t1,t2,t3,t4,rtt;int64_t x,y;
 (void)pcb;if(!p)return;
 if(s->closed||p->tot_len!=32||!IP_IS_V6(a)||!ip6_addr_cmp(ip_2_ip6(a),&s->peer)||port!=s->peer_timing){clock_other++;++s->timing_dropped;pbuf_free(p);return;}
 pbuf_copy_partial(p,b,32,0);pbuf_free(p);if(b[0]!=0x80||b[2]||b[3]!=7){++s->timing_dropped;return;}
 if(b[1]==210){++s->timing_in;memset(r,0,32);r[0]=0x80;r[1]=211;r[3]=7;memcpy(r+8,b+24,8);put64(r+16,timestamp(s));put64(r+24,timestamp(s));if(send_udp(s,r))s->failed=1;}
 else if(b[1]==211&&s->pending){
  t1=get64(b+8);if(t1!=s->pending){uint64_t d=timestamp(s)-t1;unsigned ms=(unsigned)((d>>32)*1000+(((d&0xffffffffu)*1000)>>32));clock_late++;if(ms>clock_ms)clock_ms=ms;++s->timing_dropped;return;}s->pending=0;t2=get64(b+16);t3=get64(b+24);t4=timestamp(s);
  rtt=(t4-t1)-(t3-t2);if(rtt>(UINT64_C(2)<<32)){++s->timing_dropped;return;}++s->timing_reply;clock_ok++;{unsigned ms=(unsigned)((rtt>>32)*1000+(((rtt&0xffffffffu)*1000)>>32));if(ms>clock_ms)clock_ms=ms;}
  x=(int64_t)(t2-t1);y=(int64_t)(t3-t4);s->offset+=(uint64_t)(x/2+y/2+(x%2+y%2)/2);
 }
}
static int control_send(void *v,const unsigned char *p,size_t n){
 struct mmi_live_service *s=v;
 if(mmi_lwip_send(s->control,p,n))return -1;
 if(!s->control_tx)puts("control_event=first_response_queued");
 ++s->control_tx;return 0;
}
static int control_data(void *v,const unsigned char *p,size_t n){
 struct mmi_live_service *s=v;
 if(s->closed)return -1;
 if(!s->control_rx)puts("control_event=first_request_bytes");
 ++s->control_rx;
 if(mmi_receiver_control(s->receiver,p,n,s->now)){puts("control_error=input_rejected");return -1;}
 return 0;
}
static void control_eof(void *v){struct mmi_live_service *s=v;puts("session_end=control_eof");if(mmi_receiver_eof(s->receiver))s->failed=1;s->closed=1;}
static void closed(void *v){((struct mmi_live_service *)v)->closed=1;}
static int panel_tx_command(void *v,const unsigned char *b,size_t n){
 struct mmi_live_service *s=v;
 return cp_control_cipher_send(s->event_cipher,b,n);
}
static int event_send(void *v,const unsigned char *p,size_t n){return mmi_lwip_send(((struct mmi_live_service *)v)->event,p,n)?-1:0;}
static int event_plain(void *v,const unsigned char *p,size_t n){return cp_rtsp_feed(((struct mmi_live_service *)v)->event_rtsp,p,n);}
static int event_data(void *v,const unsigned char *p,size_t n){++((struct mmi_live_service *)v)->event_rx;return cp_control_cipher_feed(((struct mmi_live_service *)v)->event_cipher,p,n);}
static void event_eof(void *v){struct mmi_live_service *s=v;puts("session_end=event_eof");s->failed=1;}
static int event_request(void *v,const struct cp_rtsp_request *r){
 struct mmi_live_service *s=v;unsigned char out[512];size_t n;
 if(r->response){
  struct panel *p=&s->panel;
  if(!r->has_cseq||!r->cseq||r->cseq>p->seq){p->other++;return 0;}
  if(r->cseq<=p->last_ack){p->duplicates++;return 0;}
  if(r->response>=200)p->last_ack=r->cseq;
  if(r->response>=200&&r->response<300)p->acks++;
  else if(r->response>=300){p->rejected++;p->remote_off=1;}
  return 0;
 }
 if(cp_rtsp_response(r,200,NULL,NULL,0,out,sizeof out,&n))return -1;
 return cp_control_cipher_send(s->event_cipher,out,n);
}
static int put_string(struct cp_plist *p,int parent,const char *key,const char *value){return cp_plist_put(p,parent,key,CP_P_STRING,value,strlen(value),0);}
/* desk test: MMI_SIZE=640x384 asks the phone for another picture size */
static unsigned ask_size(int high){
 static unsigned w,h;static int asked;
 if(!asked){const char *e=getenv("MMI_SIZE");unsigned a=0,b=0;asked=1;w=800;h=480;
  if(e&&sscanf(e,"%ux%u",&a,&b)==2&&a>=320&&a<=800&&b>=192&&b<=480&&!(a&15)&&!(b&15)){w=a;h=b;}
  if(w!=800||h!=480)fprintf(stderr,"picture_size_asked=%ux%u\n",w,h);}
 return high?h:w;
}
static unsigned ask_width(void){return ask_size(0);}
static unsigned ask_height(void){return ask_size(1);}

#include "car_icon.h"
#include "settings_live.h"
extern int mmi_ui_wanted;
/* The car's tile on the phone's home screen. Without a picture it was an empty square (car, 29 Dec). */
static int car_tile(struct cp_plist *p){
 unsigned i;int a,d;
 if(cp_plist_put(p,0,"oemIconVisible",CP_P_BOOL,NULL,0,1)<0||put_string(p,0,"oemIconLabel","MMI")<0||
    (a=cp_plist_put(p,0,"oemIcons",CP_P_ARRAY,NULL,0,0))<0)return -1;
 for(i=0;i<sizeof car_icons/sizeof *car_icons;i++)
  if((d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0))<0||
     cp_plist_put(p,d,"widthPixels",CP_P_UINT,NULL,0,car_icons[i].size)<0||cp_plist_put(p,d,"heightPixels",CP_P_UINT,NULL,0,car_icons[i].size)<0||
     cp_plist_put(p,d,"prerendered",CP_P_BOOL,NULL,0,1)<0||
     cp_plist_put(p,d,"imageData",CP_P_DATA,car_icons[i].png,car_icons[i].bytes,0)<0)return -1;
 return 0;
}
static int info(void *v,struct cp_plist *p){
 struct mmi_live_service *s=v;int a,d;
 if(cp_plist_add(p,-1,CP_P_DICT,NULL,0,0)!=0)return -1;
 if(put_string(p,0,"name","MMI3G Experimental")<0||put_string(p,0,"model","MMI3G")<0||put_string(p,0,"manufacturer","Local Development")<0||
    put_string(p,0,"sourceVersion","366.0")<0||put_string(p,0,"deviceID",s->device_id)<0||
    cp_plist_put(p,0,"features",CP_P_UINT,NULL,0,UINT64_C(0x615653aee2))<0||
    cp_plist_put(p,0,"statusFlags",CP_P_UINT,NULL,0,4)<0||cp_plist_put(p,0,"keepAliveLowPower",CP_P_BOOL,NULL,0,0)<0)return -1;
 if(cp_plist_key(p,0,"displays")<0||(a=cp_plist_add(p,0,CP_P_ARRAY,NULL,0,0))<0||(d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0))<0)return -1;
 if(put_string(p,d,"uuid","b7e6c5a0-1111-4000-8000-000000000001")<0||
    cp_plist_put(p,d,"type",CP_P_UINT,NULL,0,110)<0||
    cp_plist_put(p,d,"widthPixels",CP_P_UINT,NULL,0,ask_width())<0||cp_plist_put(p,d,"heightPixels",CP_P_UINT,NULL,0,ask_height())<0||
    cp_plist_put(p,d,"maxFPS",CP_P_UINT,NULL,0,movie_rate())<0||cp_plist_put(p,d,"features",CP_P_UINT,NULL,0,2)<0||
    cp_plist_put(p,d,"primaryInputDevice",CP_P_UINT,NULL,0,3)<0)return -1;
 if(car_tile(p)||projection_info(p,d) || mmi_music_formats(p))return -1;
 if(panel_info(p))return -1;
 return 0;
}
static int initial_setup(void *v,struct cp_airplay *control,const struct cp_plist *request,struct cp_plist *response){
 struct mmi_live_service *s=v;struct mmi_lwip_ops ops;unsigned char read[32],write[32];ip_addr_t local;int node;
 if(s->initial||s->closed||cp_airplay_event_keys(control,read,write))return -1;
 node=cp_plist_find(request,0,"timingPort");
 if(node<0||request->nodes[node].kind!=CP_P_UINT||!request->nodes[node].integer||request->nodes[node].integer>65535)goto bad;
 s->peer_timing=(unsigned)request->nodes[node].integer;
 s->event_rtsp=cp_rtsp_create(event_request,s);cp_rtsp_event_replies(s->event_rtsp);s->event_cipher=cp_control_cipher_create(read,write,event_plain,event_send,s);
 memset(read,0,32);memset(write,0,32);if(!s->event_rtsp||!s->event_cipher)goto bad;
 memset(&ops,0,sizeof ops);ops.context=s;ops.data=event_data;ops.eof=event_eof;
 s->event=mmi_lwip_listen(s->net,&s->peer,0,&ops);if(!s->event)goto bad;
 s->timing=udp_new_ip_type(IPADDR_TYPE_V6);if(!s->timing)goto bad;
 ip_addr_copy_from_ip6(local,s->local);udp_bind_netif(s->timing,s->net);
 if(udp_bind(s->timing,&local,0)!=ERR_OK||!s->timing->local_port)goto bad;
 udp_recv(s->timing,timing_received,s);
 if(cp_plist_add(response,-1,CP_P_DICT,NULL,0,0)!=0||cp_plist_put(response,0,"eventPort",CP_P_UINT,NULL,0,mmi_lwip_port(s->event))<0||
    cp_plist_put(response,0,"timingPort",CP_P_UINT,NULL,0,s->timing->local_port)<0||cp_plist_key(response,0,"enabledFeatures")<0||cp_plist_add(response,0,CP_P_ARRAY,NULL,0,0)<0)goto bad;
 s->initial=1;printf("stage=initial_setup event_port=%u timing_port=%u\n",mmi_lwip_port(s->event),s->timing->local_port);return 0;
bad:memset(read,0,32);memset(write,0,32);s->failed=1;return -1;
}
/* wireless: the phone is told the port before we know its address; 0: any, as over the cable */
unsigned mmi_live_service_fixed_port;
struct mmi_live_service *mmi_live_service_create(struct netif *net,const ip6_addr_t *peer,struct cp_wired *wired,
 const struct cp_airplay_config *c,const struct mmi_video_output *output,uint64_t now){
 struct mmi_live_service *s;struct cp_airplay_config config;struct mmi_lwip_ops ops;char local_text[48],peer_text[48];
 if(!net||!peer||!wired||!c||!output)return NULL;s=calloc(1,sizeof *s);if(!s)return NULL;s->panel.fd=-1;
 if(net->hwaddr_len!=6 || snprintf(s->device_id,sizeof s->device_id,"%02X:%02X:%02X:%02X:%02X:%02X",
    (unsigned)net->hwaddr[0],(unsigned)net->hwaddr[1],(unsigned)net->hwaddr[2],
    (unsigned)net->hwaddr[3],(unsigned)net->hwaddr[4],(unsigned)net->hwaddr[5])!=17)goto bad;
 s->started=now;
 s->net=net;s->peer=*peer;s->local=*netif_ip6_addr(net,0);s->now=s->previous=now;ip6_addr_assign_zone(&s->peer,IP6_UNICAST,net);
 memset(&ops,0,sizeof ops);ops.context=s;ops.data=control_data;ops.eof=control_eof;s->control=mmi_lwip_listen(net,peer,mmi_live_service_fixed_port,&ops);if(!s->control)goto bad;
 ip6addr_ntoa_r(&s->local,local_text,sizeof local_text);ip6addr_ntoa_r(&s->peer,peer_text,sizeof peer_text);
 config=*c;config.context=s;config.send=control_send;config.info=info;config.setup=initial_setup;config.close=closed;
 s->receiver=mmi_receiver_create(&config,wired,output,local_text,peer_text,now);if(!s->receiver)goto bad;
 s->music=mmi_music_create(net,peer);
 if(!s->music)goto bad;
 mmi_receiver_music(s->receiver,s->music);
 return s;
bad:mmi_live_service_destroy(s);return NULL;
}
const char *mmi_live_service_id(const struct mmi_live_service *s){return s?s->device_id:NULL;}
int mmi_live_service_connected(const struct mmi_live_service *s){return s && mmi_lwip_admitted(s->control);}
void mmi_live_service_report(const struct mmi_live_service *s){
 if(!s)return;
 printf("event_summary accepted=%d rejected=%u rx_chunks=%u\n",s->event?mmi_lwip_admitted(s->event):0,s->event?mmi_lwip_rejected(s->event):0,s->event_rx);
 printf("timing_summary sent=%u matched=%u incoming=%u dropped=%u\n",s->timing_sent,s->timing_reply,s->timing_in,s->timing_dropped);
 printf("control_summary elapsed_ms=%lu accepted=%d rejected=%u rx_chunks=%u tx_chunks=%u initial_setup=%d\n",
  (unsigned long)(s->now-s->started),mmi_lwip_admitted(s->control),mmi_lwip_rejected(s->control),
  s->control_rx,s->control_tx,s->initial);
}
unsigned mmi_live_service_port(const struct mmi_live_service *s){return s?mmi_lwip_port(s->control):0;}
int mmi_live_service_step(struct mmi_live_service *s,uint64_t now){
 int r;unsigned char b[32];if(!s||s->failed||now<s->previous)return -1;if(s->closed)return 1;s->now=s->previous=now;
 r=mmi_lwip_step(s->control);if(r<0){fprintf(stderr,"receiver_component_failure=control_channel\n");return -1;}if(s->closed)return s->failed?-1:1;
 if(s->event&&mmi_lwip_step(s->event)){fprintf(stderr,"receiver_component_failure=event_channel\n");return -1;}
 if(s->initial&&now-s->last_timing>=1000){memset(b,0,32);b[0]=0x80;b[1]=210;b[3]=7;s->pending=timestamp(s);put64(b+24,s->pending);s->last_timing=now;if(send_udp(s,b))return -1;++s->timing_sent;}
 {/* every five seconds: the rate on the screen, and the longest time buttons and sound had to wait */
  static uint64_t from,last;static unsigned worst;unsigned gap=last&&now>last?(unsigned)(now-last):0;last=now;if(gap>worst)worst=gap;
  mmi_gf_stream_watch();
  if(!from)from=now;
  if(now-from>=5000){mmi_gf_stream_health((unsigned)(now-from));if(s->initial)fprintf(stderr,"service_gap_max_ms=%u behind_phone_max_ms=%u\n",worst,cp_h264_lag_ms());if(s->initial){mmi_video_arrivals();fprintf(stderr,"clock_replies ok=%u late=%u other=%u slowest_ms=%u\n",clock_ok,clock_late,clock_other,clock_ms);clock_ok=clock_late=clock_other=clock_ms=0;}from=now;worst=0;}
 }
 /* Audi uses the screen: a phone with nothing new to show sends nothing, so ask for a whole picture every second */
 if(s->initial&&mmi_video_waiting()&&s->event&&s->event_cipher&&mmi_lwip_admitted(s->event)){
  static uint64_t last;if(now-last>=1000){last=now;panel_keyframe(&s->panel,panel_tx_command,s);}
 }
 if(s->initial&&mmi_receiver_frames(s->receiver)){
  static int page_used;static unsigned page_rate;
  {static uint64_t since,had;uint64_t f=mmi_receiver_frames(s->receiver);if(!since){since=now;had=f;}else if(now-since>=2000){page_rate=(unsigned)((f-had)*1000/(now-since));since=now;had=f;}}
  int connected=s->event&&s->event_cipher&&mmi_lwip_admitted(s->event);
  panel_step(&s->panel,now,mmi_panel_owned,connected?panel_tx_command:NULL,s);
  if(connected&&route_wants_idr(now)){
   int bad=panel_keyframe(&s->panel,panel_tx_command,s);
   if(!s->keyframes++||bad)printf("keyframe_request=%u rc=%d\n",s->keyframes,bad);
  }
  {/* NIGHT setting: 0 light, 1 dark, without it the phone's own choice; MMI_NIGHT_AT / MMI_IDR_AT (desk test): the other way
      round, and a full picture asked for, that many seconds after the first picture */
   static uint64_t first;static int sent,turned,asked;const char *e=getenv("MMI_NIGHT"),*a=getenv("MMI_NIGHT_AT"),*k=getenv("MMI_IDR_AT");
   int night=e&&(*e=='0'||*e=='1')&&!e[1]?*e-'0':-1;
   if(connected){
    if(!first)first=now;
    if(!sent&&night>=0){sent=1;printf("night_mode=%d rc=%d\n",night,panel_night(&s->panel,night,panel_tx_command,s));}
    if(a&&!turned&&now-first>=(uint64_t)atoi(a)*1000u){turned=1;printf("night_mode=%d rc=%d\n",night!=1,panel_night(&s->panel,night!=1,panel_tx_command,s));}
    if(k&&!asked&&now-first>=(uint64_t)atoi(k)*1000u){asked=1;printf("keyframe_test rc=%d\n",panel_keyframe(&s->panel,panel_tx_command,s));}
   }
  }
  {/* desk test: press the voice button some seconds after the first picture */
   static uint64_t due;static int done;const char *e=getenv("MMI_SIRI_AT");
   if(e&&!done&&connected){
    if(!due)due=now+(uint64_t)atoi(e)*1000u;
    else if(now>=due){int a=panel_siri(&s->panel,1,panel_tx_command,s),b2=panel_siri(&s->panel,0,panel_tx_command,s);done=1;printf("voice_button=pressed rc=%d,%d\n",a,b2);}
   }
  }
  if(connected&&!s->panel.front_at&&!s->panel.hidden)panel_front(&s->panel,now);
  if(mmi_ui_wanted){ /* later: our own settings page; until then Audi's screen, and the music plays on */
   struct panel *q=&s->panel;mmi_ui_wanted=0;printf("car_tile=%s\n",q->hidden?"already_mmi":"to_mmi");
   if(!q->hidden&&!settings_live_up()&&(!settings_live_can()||settings_live_open(q,1,page_rate))){q->hidden=1;q->leave=1;q->left_by=0;q->leaves++;q->menu_at=0;}
  }
  if(settings_live_up()){
   struct panel *q=&s->panel;int night=0;enum settings_do a=q->hidden||q->leave?SETTINGS_BACK:settings_live_step(q,&night);
   if(a==SETTINGS_NIGHT){if(night&&connected)printf("night_mode=%d rc=%d\n",night-1,panel_night(q,night-1,panel_tx_command,s));}
   else if(a!=SETTINGS_NOTHING){
    settings_live_close(q);page_used=1;
    if(a==SETTINGS_TO_MMI){q->hidden=1;q->leave=1;q->left_by=0;q->leaves++;q->menu_at=0;}
    if(a==SETTINGS_RECONNECT){ /* the start script takes this file as the wish to connect again */
     const char *f=getenv("MMI_REQUEST");int fd=f&&*f?open(f,O_WRONLY|O_CREAT,0600):-1;if(fd>=0)close(fd);
     puts("session_end=settings");return 1;}
   }
  }
  /* the page was the last thing drawn and a phone that shows nothing new sends nothing: ask for a whole picture */
  if(page_used&&connected&&!s->panel.hidden&&!s->panel.leave&&!s->panel.enter){page_used=0;printf("keyframe_after_page rc=%d\n",panel_keyframe(&s->panel,panel_tx_command,s));}
  if(s->panel.leave){
   panel_tx send=connected?panel_tx_command:NULL;
   if(s->panel.left_by&3)panel_chosen();
   if(s->panel.left_by&3){ /* RADIO or MEDIA: another source was chosen, so the phone pauses, as in newer Audis */
    if(mmi_music_playing(now)&&!panel_play(&s->panel,now,send,s))s->panel.paused=1;
    mmi_music_away(1);printf("phone_music=%s\n",s->panel.paused?"paused":"was_not_playing");
   }
   s->panel.leave=0;fprintf(stderr,"screen=mmi rc=%d n=%u\n",mmi_gf_stream_hide(),s->panel.leaves);}
  if(s->panel.enter){
   int back=mmi_gf_stream_show();s->panel.enter=0;
   /* closed here so that the next step opens the buttons for CarPlay again */
   if(!back){
    mmi_music_away(0);
    if(s->panel.paused){s->panel.paused=0;printf("phone_music=resumed rc=%d\n",panel_play(&s->panel,now,connected?panel_tx_command:NULL,s));}
    panel_close(&s->panel);s->panel.hidden=0;s->panel.lost=0;panel_front(&s->panel,now);}
   fprintf(stderr,"screen=%s rc=%d n=%u\n",back?"mmi":"carplay",back,s->panel.enters);
  }
  if(s->panel.exit_requested){puts("session_end=media_button");return 1;}
  if(s->panel.quiet_stuck){fprintf(stderr,"receiver_component_failure=audi_controls_not_restored\n");return -1;}
 }
 mmi_music_step(s->music,now);
 r=mmi_receiver_step(s->receiver,now);if(r<0)fprintf(stderr,"receiver_component_failure=control_or_video_stream\n");if(s->failed)return -1;return r;
}
uint64_t mmi_live_service_frames(const struct mmi_live_service *s){return s?mmi_receiver_frames(s->receiver):0;}
void mmi_live_service_destroy(struct mmi_live_service *s){
 if(!s)return;
 fprintf(stderr,"panel_summary layout=%d valid=%u ignored=%u reports=%u ack=%u rejected=%u other=%u\n",s->panel.layout,s->panel.accepted,s->panel.ignored,s->panel.seq,s->panel.acks,s->panel.rejected,s->panel.other);
 fprintf(stderr,"panel_health short_reads=%u unknown=%u duplicate_ack=%u tx_fail=%u\n",s->panel.short_reads,s->panel.unknown,s->panel.duplicates,s->panel.txfail);
 fprintf(stderr,"panel_actions select=%u home=%u back=%u move=%u to_mmi=%u to_carplay=%u media_exit=%d\n",s->panel.clicks,s->panel.homes,s->panel.backs,s->panel.steps,s->panel.leaves,s->panel.enters,s->panel.exit_requested);
 panel_gone();panel_close(&s->panel);s->closed=1;mmi_lwip_destroy(s->control);mmi_lwip_destroy(s->event);if(s->timing)udp_remove(s->timing);
 cp_control_cipher_destroy(s->event_cipher);cp_rtsp_destroy(s->event_rtsp);mmi_receiver_destroy(s->receiver);mmi_music_destroy(s->music);memset(s,0,sizeof *s);free(s);
}
