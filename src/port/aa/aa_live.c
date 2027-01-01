/* SPDX-License-Identifier: GPL-3.0-or-later. A wired Android Auto session on the MMI: --android MANAGER CERTIFICATE KEY. */
#include "navfile.h"
#include "android_net.h"
#include "aa_session.h"
#include "aa_usb.h"
#include "aa_sound.h"
#include "../panel.h"
#include "../settings_live.h"
#include "../status_page.h"
#include "../gf_stream.h"
#include "../pcm_output.h"
#include "../mic.h"
#include "../gps/car_gps.h"
#include "cp_h264.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef MMI_WIRELESS_SOUND
#include "aa_link.h"
/* over the air the sound comes in bursts: wait longer before the first piece, and throw nothing away before 1.25 s (the ring holds 1.36 s) */
#define SOUND_AIR link_air
#define SOUND_FIRST (link_air?14400u:4800u)
#define SOUND_KEEP (link_air?19200u:9600u)
#define SOUND_BEHIND (link_air?60000u:28800u)
#else
#define SOUND_AIR 0
#define SOUND_FIRST 4800u
#define SOUND_KEEP 9600u
#define SOUND_BEHIND 28800u
#endif
/* the edge the phone leaves empty: none for the whole 800x480, or 160x96 for a middle of 640x384 that the chip enlarges. Half of it must be whole 16-pixel blocks */
static int gap_w,gap_h;
static void choose_size(void){const char *s=getenv("MMI_ANDROID_SIZE");int small=s&&!strcmp(s,"640x384");gap_w=small?160:0;gap_h=small?96:0;printf("android_picture=%dx%d\n",800-gap_w,480-gap_h);}
extern volatile int mmi_live_stop;
extern int cp_h264_begin(struct cp_h264 *,const unsigned char *,size_t);
static struct {
 struct aa_session *aa;struct aa_usb *usb;struct mmi_video_output *out;struct cp_h264 *dec;struct panel p;
 struct aa_sound sound;struct pcm_output *pcm;unsigned fragment,offset,remaining;int16_t piece[8192];uint64_t pcm_retry;unsigned dry,quiet; /* over the air: gaps heard, and their ms */
 struct mmi_mic *mic;int mic_want,opened,ready,secure,asked_screen,away,playing,bad_video,restart;unsigned pictures,skipped,restarts,good_from;uint64_t music_at;
 const char *ended;int cable;struct gps_reader *gps;enum gps_state gps_state;unsigned gps_number;
} a;
static uint64_t ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;}
/* the phone draws in the middle of 800x480 */
static int picture(void *c,const struct cp_h264_picture *p){
 struct cp_h264_picture q=*p;unsigned s=p->stride?p->stride:p->width,cs=p->stride?p->cstride:p->width/2;const unsigned char *u=p->stride?p->u:p->i420+p->width*p->height,*v=p->stride?p->v:u+p->width*p->height/4;(void)c;
 if(p->width!=800||p->height!=480)return -1;
 if(!a.opened){static uint64_t asked;static int waits;uint64_t now=ms();int rc;
  if(waits&&now-asked<250)return 0;
  asked=now;a.opened=1;rc=a.out->open(a.out->context,800-gap_w,480-gap_h);
  if(rc==2){a.opened=0;if(!waits){waits=1;puts("display_waiting=yes");}return 0;} /* Audi uses the screen */
  if(waits){waits=0;printf("display_waiting=over rc=%d\n",rc);}
  if(rc){a.ended="display_open";return -1;}}
 q.i420=p->i420+gap_h/2*s+gap_w/2;q.u=u+gap_h/4*cs+gap_w/4;q.v=v+gap_h/4*cs+gap_w/4;q.stride=s;q.cstride=cs;
 q.width=q.visible_width=800-gap_w;q.height=q.visible_height=480-gap_h;
 if(p->ids){q.ids=p->ids+4*(gap_h/2/16*50+gap_w/2/16);q.ids_width=50;} /* the part begins on a block edge */
 else{q.buffer=NULL;q.ids=NULL;}
 if(a.out->picture(a.out->context,&q)){a.ended="display";return -1;}
 a.pictures++;if(a.restarts&&a.pictures-a.good_from>=600){a.restarts--;a.good_from=a.pictures;}return 0; /* old trouble is forgotten */
}
static size_t unit(const uint8_t *b,size_t i,size_t n){for(;i+3<n;i++)if(!b[i]&&!b[i+1]&&b[i+2]==1)return i;return n;}
static int video(void *c,const uint8_t *b,size_t n,uint64_t ts){
 static uint8_t head[1024];size_t h=0,i=unit(b,0,n),rest=n;(void)c;(void)ts;
 while(i<n){size_t e=unit(b,i+3,n);int t=b[i+3]&31;
  if(t==7||t==8){size_t k=e-i;if(k&&!b[i+k-1]&&e<n)k--;if(h+k+1<=sizeof head){head[h++]=0;memcpy(head+h,b+i,k);h+=k;}}
  else if(t==1||t==5){rest=i;break;}
  i=e;}
 if(h){
  if(a.dec)cp_h264_destroy(a.dec);
  a.dec=cp_h264_create(picture,NULL);a.restart=0;
  if(!a.dec||cp_h264_begin(a.dec,head,h)){puts("android_video=head_refused");a.bad_video=1;}else a.bad_video=0;
 }
 if(rest==n)return 0;
 if(!a.dec||a.bad_video){a.skipped++;return 0;}
 if(rest&&!b[rest-1])rest--;
 if(cp_h264_feed(a.dec,b+rest,n-rest)){
  if(a.ended)return -1;
  /* a picture we could not read: the phone starts its video again when our screen comes back */
  a.bad_video=1;a.restart=1;a.good_from=a.pictures;printf("android_video=unreadable n=%u bytes=%u\n",++a.restarts,(unsigned)(n-rest));
 }
 return 0;
}
static void sound(void *c,int ch,const uint8_t *b,size_t n,uint64_t ts){(void)c;(void)ts;if(ch==AA_MUSIC)a.music_at=ms();if(!a.away)aa_sound_put(&a.sound,ch-AA_MUSIC,b,n);}
static void sound_state(void *c,int ch,int on){(void)c;printf("android_sound=%d on=%d\n",ch-AA_MUSIC,on);aa_sound_state(&a.sound,ch-AA_MUSIC,on);}
static void mic(void *c,int on){(void)c;a.mic_want=on;printf("android_mic=%d\n",on);}
static void event(void *c,const char *w,int v){
 (void)c;printf("android_event=%s %d\n",w,v);
 if(!strcmp(w,"ready"))a.ready=1;else if(!strcmp(w,"secure"))a.secure=1;
 else if(!strcmp(w,"phone_wants_screen"))a.asked_screen=v;
 else if(!strcmp(w,"usb_write"))a.cable=1; /* the cable was pulled while we were sending */
}
static int feed(void *c,const uint8_t *b,size_t n){(void)c;return aa_feed(a.aa,b,n);}
static int nowhere(void *c,const unsigned char *b,size_t n){(void)c;(void)b;(void)n;return 0;}
static void play(uint64_t now){
 int i;
 if(a.away){if(a.pcm){pcm_close_media(a.pcm);a.pcm=NULL;}a.remaining=0;return;}
 if(!a.pcm){
  if(now<a.pcm_retry||aa_sound_waiting(&a.sound)<(a.sound.s[0].on||a.sound.s[1].on||a.sound.s[2].on?SOUND_FIRST:4800u))return; /* some of it first; a short sound that is already over needs less */
  a.pcm=pcm_open_media(48000,&a.fragment);a.remaining=0;
  if(!a.pcm||a.fragment<256||a.fragment>sizeof a.piece||a.fragment&3){if(a.pcm)pcm_close_media(a.pcm);a.pcm=NULL;a.pcm_retry=now+2000;return;}
  puts("android_sound=first_write");aa_sound_trim(&a.sound,SOUND_KEEP);
 }
 if(aa_sound_waiting(&a.sound)>SOUND_BEHIND)aa_sound_trim(&a.sound,SOUND_KEEP); /* too far behind the phone */
 if(SOUND_AIR&&!a.remaining&&pcm_level_media(a.pcm)>600*192){if(pcm_dead_media(a.pcm)){pcm_close_media(a.pcm);a.pcm=NULL;a.pcm_retry=now+500;}return;} /* the rest stays with us, where it can still be cut */
 for(i=0;i<32;i++){
  int rc;
  if(!a.remaining){if(!aa_sound_take(&a.sound,a.piece,a.fragment/4)){if(!SOUND_AIR)pcm_idle_media(a.pcm);else{unsigned q=pcm_idle_air(a.pcm);if(q){a.dry++;a.quiet+=q/192;}}break;}a.offset=0;a.remaining=a.fragment;}
  rc=pcm_write_media(a.pcm,(char *)a.piece+a.offset,a.remaining);
  if(!rc)break;
  if(rc<0||(unsigned)rc>a.remaining){pcm_close_media(a.pcm);a.pcm=NULL;a.pcm_retry=now+500;break;}
  a.offset+=(unsigned)rc;a.remaining-=(unsigned)rc;
 }
}
static void speak(uint64_t now){
 static short b[1024];int i;
 if(a.mic_want&&!a.mic&&!(a.mic=mmi_mic_open(16000))){puts("android_mic=unavailable");a.mic_want=0;}
 if(!a.mic_want&&a.mic){mmi_mic_close(a.mic);a.mic=NULL;}
 for(i=0;a.mic&&i<4&&mmi_mic_take(a.mic,b,1024);i++)aa_mic_data(a.aa,(const uint8_t *)b,sizeof b,now*1000);
}
/* the car's place, once a second; never waits, never logs the place */
static void position(void){
 struct gps_fix f;unsigned n=0;uint8_t b[80];enum gps_state s;
 if(!a.gps)return;
 s=gps_latest(a.gps,&f,&n);
 if(s!=a.gps_state){a.gps_state=s;printf("car_position=%s\n",gps_state_name(s));}
 if(!a.secure)aa_offer_location(a.aa,s==GPS_OK);
 if(s!=GPS_OK||n==a.gps_number)return;
 a.gps_number=n;aa_location(a.aa,b,gps_android(&f,b,sizeof b));if(n%20==1)printf("car_position_sent=%u\n",n);
}
static void tap(int key,uint64_t now){aa_key(a.aa,key,1,now);aa_key(a.aa,key,0,now);mmi_gf_stream_pressed();}
/* 1: end the session */
static int controls(uint64_t now){
 struct panel *p=&a.p;static uint64_t since;static unsigned had,rate;
 if(!since||now-since>=2000){if(since)rate=(unsigned)((a.pictures-had)*1000u/(now-since));since=now;had=a.pictures;}
 panel_step(p,now,mmi_panel_owned,nowhere,NULL);
 if(!p->front_at&&!p->hidden)panel_front(p,now);
 if(a.asked_screen==2&&!settings_live_up()&&!p->hidden){ /* its own way out leads to our page, as CarPlay's car tile does */
  if(!settings_live_can()||settings_live_open(p,2,rate)){p->hidden=1;p->leave=1;p->left_by=0;p->leaves++;p->menu_at=0;}
 }
 a.asked_screen=0;
 if(settings_live_up()){
  int night=0;enum settings_do d=p->hidden||p->leave?SETTINGS_BACK:settings_live_step(p,&night);
  if(d==SETTINGS_NIGHT){if(night)aa_night(a.aa,night-1);}
  else if(d!=SETTINGS_NOTHING){
   settings_live_close(p);p->page=1;p->page_wheel=p->page_presses=p->page_backs=0;
   if(d==SETTINGS_TO_MMI){p->hidden=1;p->leave=1;p->left_by=0;p->leaves++;p->menu_at=0;}
   if(d==SETTINGS_RECONNECT){const char *f=getenv("MMI_REQUEST");int fd=f&&*f?open(f,O_WRONLY|O_CREAT,0600):-1;if(fd>=0)close(fd);a.ended="settings";return 1;}
   if(!p->hidden){aa_front(a.aa,0);aa_front(a.aa,1);}
  }
 }else if(!p->hidden){
  if(p->page_wheel)aa_turn(a.aa,p->page_wheel,now),mmi_gf_stream_pressed();
  for(;p->page_presses>0;p->page_presses--)tap(AA_KEY_ENTER,now);
  for(;p->page_backs>0;p->page_backs--)tap(AA_KEY_BACK,now);
  if(p->page_media&1)tap(AA_KEY_NEXT,now);
  if(p->page_media&2)tap(AA_KEY_PREV,now);
  if(p->page_voice)tap(AA_KEY_VOICE,now);
  p->page_wheel=p->page_presses=p->page_backs=p->page_turns=0;p->page_media=0;p->page_voice=0;
 }
 if(p->leave){
  if(p->left_by&3){panel_chosen();a.playing=a.music_at&&ms()-a.music_at<1500;if(a.playing)tap(AA_KEY_PAUSE,now);a.away=1;aa_sound_clear(&a.sound);printf("phone_music=%s\n",a.playing?"paused":"was_not_playing");}
  p->leave=0;aa_front(a.aa,0);fprintf(stderr,"screen=mmi rc=%d n=%u\n",mmi_gf_stream_hide(),p->leaves);
 }
 if(p->enter){
  int back=mmi_gf_stream_show();p->enter=0;
  if(!back){
   if(a.away&&a.playing)tap(AA_KEY_PLAY,now);
   a.away=a.playing=0;panel_close(p);p->hidden=0;p->lost=0;panel_front(p,now);aa_front(a.aa,0);aa_front(a.aa,1);
  }
  fprintf(stderr,"screen=%s rc=%d n=%u\n",back?"mmi":"android",back,p->enters);
 }
 if(a.restart&&!p->hidden&&!settings_live_up()){a.restart=0;if(a.restarts>8){a.ended="video";return 1;}aa_front(a.aa,0);aa_front(a.aa,1);}
 if(p->exit_requested){a.ended="media_button";return 1;}
 if(p->quiet_stuck){a.ended="audi_controls_not_restored";return 1;}
 return 0;
}
static int begin_session(const char *cert,const char *key){
 struct aa_ops o={NULL,aa_usb_send,video,sound,sound_state,mic,event};struct aa_settings s;const char *n=getenv("MMI_NIGHT");
 memset(&s,0,sizeof s);s.air=SOUND_AIR;s.margin_w=gap_w;s.margin_h=gap_h;s.dpi=gap_w?140:160;s.night=n&&*n=='1';s.right_hand_drive=1;s.cert_file=cert;s.key_file=key;o.ctx=a.usb;
 aa_close(a.aa);a.secure=a.ready=0;a.aa=aa_open(&o,&s);
 return a.aa&&!aa_begin(a.aa)?0:-1;
}
int mmi_android(struct mmi_video_output *out,const char *cert,const char *key){
 uint64_t now,start=ms(),told=0,beat=0,tried=0;int up=0,seen=0,rc=0,attempts=0,answer=0,woken=0;struct timespec wait={0,2000000L};
 choose_size();
 a.out=out;a.p.fd=-1;a.p.page=1;a.p.native=1;a.p.seq=1;a.ended=NULL;
 mmi_status_android();{extern void mmi_status_wireless(void);const char *e=getenv("MMI_ANDROID_AIR");if(e&&*e)mmi_status_wireless();}mmi_status_attach(out);mmi_status_stage("android_find");
 if(access(cert,R_OK)||access(key,R_OK)){a.ended="no_certificate";rc=40;goto done;}
 if(!(a.usb=aa_usb_open())){a.ended="usb_service";rc=66;goto done;}
 {const char *g=getenv("MMI_GPS");if(g&&*g=='1')a.gps=gps_open(getenv("MMI_GPS_FILE"));}
 for(;;){
  int r=0;now=ms();
  if(mmi_live_stop){a.ended="stopped";break;}
  navfile_tick();
  if(!beat||now-beat>=5000){beat=now;alarm(30);if(seen){mmi_gf_stream_health(5000);printf("android_pictures=%u skipped=%u sound_waiting=%u dropped=%u behind=%u\n",a.pictures,a.skipped,aa_sound_waiting(&a.sound),a.sound.dropped,cp_h264_lag_ms());if(SOUND_AIR)printf("android_sound gaps=%u silent_ms=%u\n",a.dry,a.quiet);}}
  if(!up){
   int k=aa_usb_connect(a.usb,now);
   if(k<0){a.ended=aa_usb_why(a.usb);rc=45;break;}
   if(!k){mmi_status_stage(aa_usb_stage(a.usb)==1?"android_switch":"android_find");nanosleep(&wait,NULL);continue;}
   up=1;tried=now;attempts=1;mmi_status_stage("android_open");if(begin_session(cert,key)){a.ended="session_start";rc=46;break;}
  }
  position();
  if(a.secure)android_net_start(a.usb);
  r=aa_usb_read(a.usb,feed,NULL,&answer);
  if(r<0||a.cable){a.ended="unplugged";rc=seen?0:19;break;}
  if(r==2){if(answer>0){a.ended="phone_ended";rc=seen?0:47;}else{if(!a.ended)a.ended="protocol";rc=48;}break;}
  if(!a.secure&&!woken&&aa_usb_found(a.usb)&&now-tried>4000){ /* left in accessory mode by an earlier session */
   woken=1;
   if(!aa_usb_restart_phone(a.usb)){
    android_net_stop();navfile_end();aa_close(a.aa);a.aa=NULL;aa_usb_close(a.usb);
    if(!(a.usb=aa_usb_open())){a.ended="usb_service";rc=66;break;}
    up=0;continue;
   }
  }
  if(!a.secure&&now-tried>12000){ /* the phone hears nothing before its own app is open: ask again */
   if(++attempts>8){a.ended="phone_did_not_answer";rc=49;break;}
   printf("android_try=%d\n",attempts);tried=now;if(begin_session(cert,key)){a.ended="session_start";rc=46;break;}
  }else if(a.secure&&aa_tick(a.aa,now)&&!a.cable){a.ended="phone_silent";rc=50;break;}
  now=ms(); /* a picture may have been decoded since */
  if(!a.ready)mmi_status_stage(a.secure?"android_services":"android_open");
  else{
   if(!a.opened)mmi_status_stage("android_video");
   if(!seen&&!a.opened&&now-start>240000){a.ended="no_picture";rc=53;break;}
   if(a.opened&&controls(now))break;
   play(now);speak(now);
   mmi_gf_stream_watch();
   if(!seen&&mmi_gf_stream_phone_shown()){seen=1;puts("receiver_first_frame=1");}
  }
  if(a.cable)continue; /* ends at the top, as unplugged */
  if(a.ended){rc=52;break;}
  if(now-told>1000){told=now;fflush(stdout);}
  if(!r)nanosleep(&wait,NULL);
 }
done:
 printf("session_end=%s rc=%d pictures=%u\n",a.ended?a.ended:"asked",rc,a.pictures);
 alarm(20);
 android_net_stop();
 gps_close(a.gps);a.gps=NULL;
 if(a.mic)mmi_mic_close(a.mic);
 if(a.pcm)pcm_close_media(a.pcm);
 if(a.aa&&a.usb&&!aa_usb_gone(a.usb)&&a.secure)aa_goodbye(a.aa);
 settings_live_close(&a.p);panel_gone();panel_close(&a.p);
 navfile_end();aa_close(a.aa);
 mmi_status_finish(rc,a.ended,mmi_live_stop);
 if(a.opened)out->close(out->context);
 cp_h264_destroy(a.dec);
 aa_usb_close(a.usb);
 return a.p.quiet?1:rc;
}
