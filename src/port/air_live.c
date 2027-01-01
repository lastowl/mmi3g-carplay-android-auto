/* SPDX-License-Identifier: GPL-3.0-only
 * See air_live.h. Prints no address, name or password. */
#include "air_live.h"
#include "carkit_live.h"
#include "live_service.h"
#include "cp_identity.h"
#include "monocypher.h"
#include "monocypher-ed25519.h"
#include "lwip/init.h"
#include "lwip/pbuf.h"
#include "lwip/timeouts.h"
#include "lwip/ethip6.h"
#include "lwip/nd6.h"
#include "netif/ethernet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <dlfcn.h>
extern unsigned mmi_live_service_fixed_port;extern volatile int mmi_live_stop;
static const struct mmi_air_live *L;static int dead,trouble;static uint64_t heard;static unsigned long in,out,cut;static struct netif nif;static ip6_addr_t peer;static int peer_known;static unsigned port,others;
static uint64_t ms(void *v){struct timespec t;(void)v;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static uint64_t began;static void say(const char *t){printf("t=%lu %s\n",(unsigned long)(ms(0)-began),t);}
#ifndef __QNXNTO__
u32_t sys_now(void){return (u32_t)ms(NULL);}
#endif
static int bt_gone; /* the phone may leave Bluetooth once CarPlay runs over Wi-Fi */
static ptrdiff_t rd(void *v,uint8_t *p,size_t n,uint32_t w){ssize_t k=read(L->bt_in,p,n);(void)v;(void)w;if(k>0)return k;if(k<0&&(errno==EAGAIN||errno==EINTR))return -2;bt_gone=1;return -2;}
static ptrdiff_t wr(void *v,const uint8_t *p,size_t n,uint32_t w){ssize_t k=write(L->bt_out,p,n>1024?1024:n);(void)v;(void)w;if(k>0)return k;if(k<0&&(errno==EAGAIN||errno==EINTR))return -2;bt_gone=1;return -2;}
static err_t send_frame(struct netif *n,struct pbuf *p){unsigned char f[1518];int r;(void)n;if(p->tot_len>sizeof f)return ERR_BUF;pbuf_copy_partial(p,f,p->tot_len,0);
 r=L->send(L->link,f,p->tot_len);if(r){if(r>0)trouble++;else dead=1;return ERR_IF;}out++;return ERR_OK;}
static err_t start_if(struct netif *n){n->name[0]='a';n->name[1]='r';n->mtu=1500;n->flags=NETIF_FLAG_ETHERNET|NETIF_FLAG_BROADCAST;n->linkoutput=send_frame;n->output_ip6=ethip6_output;return ERR_OK;}
/* the first call to our port says which device is the phone. Only ever our port, which was told over Bluetooth alone;
 * who calls must still pass the receiver's own checks. */
static unsigned char phone6[16];static int phone6_known;static unsigned long hellos;
static void who(const unsigned char *p,size_t n){
 if(phone6_known&&n>=54&&!memcmp(p+22,phone6,16)){static unsigned k;if(k++<25)printf("t=%lu phone next=%u kind=%u to=%s\n",(unsigned long)(ms(0)-began),p[20],n>54&&p[20]==58?p[54]:0,memcmp(p+38,netif_ip6_addr(&nif,0)->addr,16)?"other":"us");}
 if(n<74||p[12]!=0x86||p[13]!=0xdd||p[20]!=6||(p[67]&18)!=2||p[56]*256u+p[57]!=port||memcmp(p+38,netif_ip6_addr(&nif,0)->addr,16))return;
 if(p[22]!=0xfe||(p[23]&0xc0)!=0x80)return;
 if(peer_known){if(memcmp(peer.addr,p+22,16))others++;return;}
 memset(&peer,0,sizeof peer);memcpy(peer.addr,p+22,16);ip6_addr_assign_zone(&peer,IP6_UNICAST,&nif);peer_known=1;}
static int net(void);
static struct mmi_live_service *svc;static struct cp_airplay_config air;static struct mmi_carkit_live *kit;
/* what kind of frame came in, for the first ones: no address is printed */
static void kind(const unsigned char *b,size_t n){static unsigned k;const unsigned char *me=(const unsigned char *)netif_ip6_addr(&nif,0)->addr;int us;if(k>=40||n<58||(b[20]==17&&b[56]*256u+b[57]==5353))return;k++;us=!memcmp(b+38,me,16);
 if(b[20]==58||(!b[20]&&n>=66))printf("t=%lu frame icmp6=%u to=%s asks_for_us=%d\n",(unsigned long)(ms(0)-began),b[20]?b[54]:b[62],us?"us":"group",b[20]==58&&b[54]==135&&n>=78&&!memcmp(b+62,me,16));
 else printf("t=%lu frame next=%u to=%s port=%s\n",(unsigned long)(ms(0)-began),b[20],us?"us":"group",b[20]==6||b[20]==17?(b[56]*256u+b[57]==port?"ours":b[56]*256u+b[57]==5353?"mdns":"other"):"-");}
static void got(const unsigned char *b,size_t n){struct pbuf *q;in++;kind(b,n);who(b,n);if(peer_known&&n>=54&&b[12]==0x86&&b[13]==0xdd&&!memcmp(b+22,peer.addr,16))heard=ms(0);
 if(peer_known&&!svc){
  svc=mmi_live_service_create(&nif,&peer,mmi_carkit_live_wired(kit),&air,L->video,ms(0));if(!svc){say("receiver=not_created");dead=1;return;}say("phone_called=1 receiver=created");}
 if(n>1518){cut++;return;}
 if(!(q=pbuf_alloc(PBUF_RAW,(u16_t)n,PBUF_POOL))){cut++;return;}pbuf_take(q,b,(u16_t)n);if(nif.input(q,&nif)!=ERR_OK)pbuf_free(q);}
/* Home only: some home routers do not pass the phone's neighbour search on to us. So we ask for the phone's address first:
 * an ordinary neighbour question, which also tells the phone where we are. In the car we are the access point ourselves. */
static void hello_phone(void){unsigned char f[86];unsigned long c=0;int i;const unsigned char *me=(const unsigned char *)netif_ip6_addr(&nif,0)->addr;
 memset(f,0,sizeof f);f[0]=f[1]=0x33;f[2]=0xff;memcpy(f+3,phone6+13,3);memcpy(f+6,nif.hwaddr,6);f[12]=0x86;f[13]=0xdd;f[14]=0x60;f[19]=32;f[20]=58;f[21]=255;memcpy(f+22,me,16);
 f[38]=0xff;f[39]=2;f[49]=1;f[50]=0xff;memcpy(f+51,phone6+13,3);f[54]=135;memcpy(f+62,phone6,16);f[78]=1;f[79]=1;memcpy(f+80,nif.hwaddr,6);
 for(i=22;i<86;i+=2)c+=f[i]*256u+f[i+1];c+=32+58;while(c>>16)c=(c&0xffff)+(c>>16);c=~c&0xffff;f[56]=c>>8;f[57]=c&255;if(!L->send(L->link,f,86))hellos++;}
extern int mmi_music_offer_aac;
static void frame_in(void *v,const unsigned char *b,size_t n){(void)v;got(b,n);}
static int net(void){if(L->poll(L->link,frame_in,NULL)<0)dead=1;sys_check_timeouts();return dead;}
struct mem {unsigned char id[128],key[32];size_t n;};
static int look(void *v,const unsigned char *id,size_t n,unsigned char k[32]){struct mem *p=v;if(!p->n||p->n!=n||memcmp(p->id,id,n))return -1;memcpy(k,p->key,32);return 0;}
static int keep(void *v,const unsigned char *id,size_t n,const unsigned char k[32]){struct mem *p=v;if(!n||n>sizeof p->id||(p->n&&(p->n!=n||memcmp(p->id,id,n))))return -1;memcpy(p->id,id,n);memcpy(p->key,k,32);p->n=n;return 0;}
int mmi_air_live(const struct mmi_air_live *cfg,const char **ended){
 char set[6][80]={{0}},l[200],err[192]="",local[48];const char *key[]={"name","btmac","ssid","pass","channel","wpa3"},*why="asked";int i,rc=0,offered=0,started=0,state=-1,stage=0;FILE *f;unsigned x[6];
 struct cp_soft_identity *id=NULL;struct cp_wired_config w;mmi_ld_stream st;unsigned char secret[64],seed[32],pub[32];uint64_t end,beat=0,said=0,offered_at=0;unsigned long frames=0;struct mem m;
 L=cfg;began=ms(0);dead=trouble=peer_known=phone6_known=bt_gone=0;in=out=cut=hellos=0;others=0;svc=NULL;kit=NULL;heard=0;memset(&nif,0,sizeof nif);memset(&m,0,sizeof m);
 if(!dlopen(L->crypto,RTLD_NOW|RTLD_LOCAL)||!(f=fopen(L->settings,"r"))){why="settings";rc=65;goto out;}
 while(fgets(l,sizeof l,f)){char *e=strchr(l,'=');l[strcspn(l,"\r\n")]=0;if(!e)continue;*e++=0;for(i=0;i<6;i++)if(!strcmp(l,key[i]))snprintf(set[i],80,"%s",e);}fclose(f);memset(l,0,sizeof l);
 if(!(id=cp_identity_open(L->identity_dir,L->crypto,err,sizeof err))){printf("identity=%s\n",err);why="identity";rc=65;goto out;}
 if(sscanf(set[1],"%2x:%2x:%2x:%2x:%2x:%2x",x,x+1,x+2,x+3,x+4,x+5)!=6||!set[2][0]){why="settings";rc=65;goto out;}
 memset(&w,0,sizeof w);w.name=set[0][0]?set[0]:"MMI";w.model="Native Receiver";w.manufacturer="Local Development";w.serial="K0942-DEVELOPMENT";w.firmware="1.1";w.hardware="SH7785";w.identity=cp_identity_provider(id);
 w.wireless=1;w.ssid=set[2];w.password=set[3];w.channel=atoi(set[4]);w.wpa3=atoi(set[5]);for(i=0;i<6;i++)w.bluetooth[i]=(unsigned char)x[i];w.car_position=L->position;
 /* Wi-Fi first: nothing is said to the phone before our own side is ready */
 lwip_init();if(!netif_add_noaddr(&nif,NULL,start_if,ethernet_input)){why="network";rc=31;goto out;}
 nif.hwaddr_len=6;memcpy(nif.hwaddr,L->mac,6);netif_set_default(&nif);netif_create_ip6_linklocal_address(&nif,1);netif_set_link_up(&nif);netif_set_up(&nif);
 end=ms(0)+6000;while(!ip6_addr_ispreferred(netif_ip6_addr_state(&nif,0))){
  if(mmi_live_stop)goto out;
  if(net()||ms(0)>end||ip6_addr_isduplicated(netif_ip6_addr_state(&nif,0))){why="wifi_address";rc=67;goto out;}
  usleep(5000);}
 ip6addr_ntoa_r(netif_ip6_addr(&nif,0),local,sizeof local);say("wifi=ready");
 {int (*rnd)(unsigned char *,int)=(int(*)(unsigned char *,int))dlsym(RTLD_DEFAULT,"RAND_bytes");unsigned short r;void *h=dlopen(L->crypto,RTLD_NOW);if(!rnd&&h)rnd=(int(*)(unsigned char *,int))dlsym(h,"RAND_bytes");
  memset(&air,0,sizeof air);if(!rnd||rnd(air.seed,32)!=1||rnd((unsigned char *)&r,2)!=1){why="random";rc=68;goto out;}port=50000+r%10000;}
 memcpy(seed,air.seed,32);crypto_ed25519_key_pair(secret,pub,seed);memset(secret,0,64);memset(seed,0,32);mmi_live_service_fixed_port=port;mmi_music_offer_aac=1;
 if(L->notes){char path[512],a6[64]="";FILE *a;ip6_addr_t y;snprintf(path,sizeof path,"%s/phone6.txt",L->notes);if((a=fopen(path,"r"))){if(fgets(a6,sizeof a6,a)){a6[strcspn(a6,"\r\n")]=0;if(ip6addr_aton(a6,&y)){memcpy(phone6,y.addr,16);phone6_known=1;}}fclose(a);}
  /* for the announcement on the network (home.py): what the phone is told over Bluetooth too */
  snprintf(path,sizeof path,"%s/announce.txt",L->notes);if((a=fopen(path,"w"))){const unsigned char *k=L->mac;fprintf(a,"%u %s %02X:%02X:%02X:%02X:%02X:%02X ",port,local,k[0],k[1],k[2],k[3],k[4],k[5]);for(i=0;i<32;i++)fprintf(a,"%02x",pub[i]);fputs("\n",a);fclose(a);}}
 air.identifier=(const unsigned char *)"MMI3G-K0742-EXPERIMENT";air.identifier_length=22;air.identity=w.identity;air.crypto_library=L->crypto;air.store.context=&m;air.store.lookup=look;air.store.save=keep;
 fcntl(L->bt_in,F_SETFL,fcntl(L->bt_in,F_GETFL)|O_NONBLOCK);fcntl(L->bt_out,F_SETFL,fcntl(L->bt_out,F_GETFL)|O_NONBLOCK);
 memset(&st,0,sizeof st);st.read=rd;st.write=wr;st.now_ms=ms;if(!(kit=mmi_carkit_live_create(&st,&w))){why="link";rc=70;goto out;}
 if(L->position&1)mmi_carkit_live_position(kit,L->gps);
 while(!mmi_live_stop){enum cp_wired_state q;uint64_t t;
  if(net()){why="wifi_broken";rc=32;break;}
  if(!bt_gone&&mmi_carkit_live_step(kit)){
   /* once CarPlay runs over Wi-Fi, a lost Bluetooth link costs the directions, not the session */
   if(svc&&frames){bt_gone=2;say("bluetooth=link_lost wifi_goes_on=1");}else{why="bluetooth_link";rc=49;break;}}
  if(bt_gone==1){bt_gone=2;say(svc?"bluetooth=left_by_phone wifi_goes_on=1":"bluetooth=closed_before_wifi");if(!svc){why="bluetooth_closed";rc=49;break;}}
  q=cp_wired_state(mmi_carkit_live_wired(kit));if((int)q!=state){static const char *nm[]={"identify","certificate","available","started","failed","closed"};state=q;snprintf(l,sizeof l,"link=%s",nm[q]);say(l);}
  t=ms(0);
  if(q==CP_W_AVAILABLE&&!offered){char dev[18];const unsigned char *k=L->mac;snprintf(dev,sizeof dev,"%02X:%02X:%02X:%02X:%02X:%02X",k[0],k[1],k[2],k[3],k[4],k[5]);
   offered=1;offered_at=t;stage=1;if(cp_wired_endpoint(mmi_carkit_live_wired(kit),local,port,pub,"366.0",dev)){why="endpoint";rc=51;break;}say("endpoint=ready");}
  if(q==CP_W_STARTED&&!started){started=1;say("start=sent");}
  {static uint64_t next;if(phone6_known&&!svc&&hellos<40&&t>=next&&(state==CP_W_AVAILABLE||state==CP_W_STARTED)){next=t+1000;hello_phone();}}
  if(!svc&&offered&&L->no_call_ms&&t-offered_at>L->no_call_ms){why="phone_never_called";rc=20;break;}
  if(svc){int r;if(stage<2)stage=2;
   r=mmi_live_service_step(svc,t);frames=(unsigned long)mmi_live_service_frames(svc);
   if(r){say(r<0?"receiver=failed":"receiver=closed");why=r<0?"receiver_failed":"phone_ended";rc=r<0?52:frames?0:53;break;}
   if(frames&&stage<3){stage=3;say("first_picture=1");}
   /* It answers our clock question every second, so a phone that says nothing at all has gone: no cable tells us. */
   if(!heard)heard=t;
   if(t>heard&&t-heard>=1500&&t-said>=1000){said=t;printf("t=%lu phone_silent_ms=%lu\n",(unsigned long)(t-began),(unsigned long)(t-heard));}
   if(L->silent_ms&&t>heard&&t-heard>=L->silent_ms){why="phone_gone";rc=frames?0:19;break;}}
  if(t-beat>=5000){beat=t;printf("t=%lu frames_in=%lu frames_out=%lu pictures=%lu other_callers=%u\n",(unsigned long)(t-began),in,out,frames,others);}
  if(L->tick&&L->tick(L->tick_ctx,t,stage,frames)){why="screen";rc=frames?0:53;break;}
  usleep(1000);}
 if(mmi_live_stop&&!rc&&!frames)rc=53;
out:
 printf("air_end=%s rc=%d pictures=%lu frames_in=%lu frames_out=%lu too_long_or_no_room=%lu send_full=%d other_callers=%u hellos=%lu\n",why,rc,frames,in,out,cut,trouble,others,hellos);
 if(svc){mmi_live_service_report(svc);mmi_live_service_destroy(svc);svc=NULL;}if(kit){mmi_carkit_live_destroy(kit);kit=NULL;}
 if(nif.state||nif.input){netif_set_down(&nif);netif_set_link_down(&nif);netif_remove(&nif);}
 if(id)cp_identity_close(id);memset(set,0,sizeof set);memset(&m,0,sizeof m);if(ended)*ended=why;return rc;}
