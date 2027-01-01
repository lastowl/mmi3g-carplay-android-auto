/* SPDX-License-Identifier: GPL-3.0-or-later
 * The iPhone's hotspot interface beside CarPlay's. Included by stack_test.c after its cable code (uses struct bulk, ep0 ...).
 * Order matters (desk, 30 Dec): switched on after configuration 6 and before CarPlay's network, CarPlay runs beside it;
 * switched on or off while CarPlay runs, CarPlay ends. So hot_choose() only switches on, and nothing here switches it off.
 * Whatever fails here means "no internet" and never "no CarPlay". Off unless MMI_INTERNET=1. */
#include "tether_usb.h"
#include "internet.h"
#define HOT_SLOTS 4
#define HOT_BUFFER 4096 /* one frame a transfer (we never ask for packed ones); the same limit as CarPlay's own reads */
struct hot;
struct hot_slot {struct hot *h;struct usbd_urb *urb;unsigned char *buf;int pending,completed,error;unsigned received,status;};
struct hot {
 struct context *c;struct mmi_phone_snapshot phone;struct tether_if t;unsigned char mac[6];int chosen;
 struct usbd_connection *connection;struct usbd_device *device;struct usbd_pipe *in,*out;
 usbd_device_ident_t filter;usbd_funcs_t funcs;usbd_device_instance_t instance;
 pthread_mutex_t lock;int ready,removed,closing,failed;
 struct hot_slot rx[HOT_SLOTS];unsigned head;
 struct usbd_urb *tx;unsigned char *txbuf;int tx_busy,tx_error;int (*bulk)(struct usbd_urb *,_uint32,void *,_uint32);
 pthread_t asker;int asking,asker_done,carrier;
 struct internet *net;uint64_t said;enum inet_state state;uint32_t seed;
};
static struct hot hot={0};
static int hot_wanted(void){const char *e=getenv("MMI_INTERNET");return e&&!strcmp(e,"1");}
/* called with the device attached, configuration 6 active and CarPlay's network still untouched */
static void hot_choose(struct context *c,struct usbd_device *d,const struct mmi_phone_snapshot *p,int (*alternate)(struct usbd_device *,_uint8,_uint8)){
 struct ep0 e;unsigned i,n,total;int found=-1,rc;
 if(!hot_wanted())return;
 hot.chosen=0;
 if(open_ep0(c,d,&e)){puts("internet=no reason=control_pipe");return;}
 for(i=0;i<8&&found;i++){
  if(control(&e,6,0,0x200|i,0,9,&n,NULL)||n!=9||e.buffer[1]!=2)break;
  total=le16(e.buffer+2);if(e.buffer[5]!=p->network.configuration)continue;
  if(total<9||total>4096||control(&e,6,0,0x200|i,0,total,&n,NULL)||n!=total)break;
  found=tether_find(e.buffer,n,&hot.t);
 }
 if(found)puts("internet=no reason=no_hotspot_interface");
 else if(control(&e,TETHER_GET_MAC,0xc0,0,hot.t.number,6,&n,NULL)||n!=6)puts("internet=no reason=no_address");
 else{
  memcpy(hot.mac,e.buffer,6);rc=alternate(d,(_uint8)hot.t.number,(_uint8)hot.t.alternate);
  printf("internet_interface=%u alternate=%u in=%02x out=%02x result=%d\n",hot.t.number,hot.t.alternate,hot.t.in,hot.t.out,rc);
  hot.chosen=!rc;
 }
 close_ep0(&e);
}
static int hot_same(usbd_device_instance_t *i){return i->path==hot.phone.bus&&i->devno==hot.phone.address&&i->generation==hot.phone.generation;}
static void hot_inserted(struct usbd_connection *c,usbd_device_instance_t *i){
 (void)c;pthread_mutex_lock(&hot.lock);
 if(!hot.closing&&hot_same(i)&&i->config==hot.t.configuration&&i->iface==hot.t.number&&i->alternate==hot.t.alternate){hot.instance=*i;hot.ready=1;}
 pthread_mutex_unlock(&hot.lock);
}
static void hot_removed(struct usbd_connection *c,usbd_device_instance_t *i){(void)c;pthread_mutex_lock(&hot.lock);if(hot_same(i))hot.removed=1;pthread_mutex_unlock(&hot.lock);}
static void hot_received(struct usbd_urb *u,struct usbd_pipe *p,void *v){
 struct hot_slot *s=v;_uint32 status=0,n=0;int rc=s->h->c->a.status(u,&status,&n);(void)p;
 pthread_mutex_lock(&hot.lock);s->received=(unsigned)n;s->status=(unsigned)status;s->error=rc;s->completed=1;pthread_mutex_unlock(&hot.lock);
}
static void hot_sent(struct usbd_urb *u,struct usbd_pipe *p,void *v){
 _uint32 status=0,n=0;int rc=hot.c->a.status(u,&status,&n);(void)p;(void)v;
 pthread_mutex_lock(&hot.lock);hot.tx_busy=0;if(rc||(status&USBD_URB_STATUS_MASK)!=USBD_STATUS_CMP)hot.tx_error=1;pthread_mutex_unlock(&hot.lock);
}
static int hot_queue(struct hot_slot *s){
 int rc;pthread_mutex_lock(&hot.lock);s->completed=0;s->pending=1;pthread_mutex_unlock(&hot.lock);
 rc=hot.bulk(s->urb,URB_DIR_IN|URB_SHORT_XFER_OK,s->buf,HOT_BUFFER);
 if(!rc)rc=hot.c->a.io(s->urb,hot.in,hot_received,s,USBD_TIME_INFINITY);
 if(rc){pthread_mutex_lock(&hot.lock);s->pending=0;pthread_mutex_unlock(&hot.lock);}
 return rc;
}
static int hot_out(void *v,const uint8_t *b,size_t n){
 int busy,bad;(void)v;pthread_mutex_lock(&hot.lock);busy=hot.tx_busy;bad=hot.removed||hot.closing||hot.tx_error;if(!busy&&!bad)hot.tx_busy=1;pthread_mutex_unlock(&hot.lock);
 if(bad||!n||n>HOT_BUFFER){if(!bad&&!busy){pthread_mutex_lock(&hot.lock);hot.tx_busy=0;pthread_mutex_unlock(&hot.lock);}return -1;}
 if(busy)return 0;
 memcpy(hot.txbuf,b,n);
 if(hot.bulk(hot.tx,URB_DIR_OUT,hot.txbuf,(_uint32)n)||hot.c->a.io(hot.tx,hot.out,hot_sent,NULL,3000)){pthread_mutex_lock(&hot.lock);hot.tx_busy=0;hot.tx_error=1;pthread_mutex_unlock(&hot.lock);return -1;}
 return 1;
}
static uint32_t hot_random(void *v){(void)v;hot.seed=hot.seed*1103515245u+12345u;return hot.seed^(uint32_t)bulk_ms()<<13^hot.seed>>16;}
/* "is the hotspot on?" once a second; a control request waits for its answer, so it has a thread of its own */
static void *hot_ask(void *v){
 struct ep0 e;unsigned n,k;int on,stop=0,ok=!open_ep0(hot.c,hot.device,&e);(void)v;
 while(ok&&!stop){
  on=control(&e,TETHER_CARRIER,0xc0,0,hot.t.number,4,&n,NULL)?-1:tether_carrier(e.buffer,n);
  pthread_mutex_lock(&hot.lock);if(on>=0)hot.carrier=on;stop=hot.closing||hot.removed;pthread_mutex_unlock(&hot.lock);
  for(k=0;k<20&&!stop;k++){pause_ms(NULL,50);pthread_mutex_lock(&hot.lock);stop=hot.closing||hot.removed;pthread_mutex_unlock(&hot.lock);}
 }
 if(ok)close_ep0(&e);
 pthread_mutex_lock(&hot.lock);hot.asker_done=1;pthread_mutex_unlock(&hot.lock);return NULL;
}
static int hot_pipes(void){
 struct usbd_desc_node *root=NULL;int ci,ii,ei;struct context *c=hot.c;
 if(!c->a.device(hot.device,&root)||!root)return -1;
 for(ci=0;ci<8;ci++){
  struct usbd_desc_node *cn=NULL;usbd_descriptors_t *cfg=c->a.parse(hot.device,root,2,ci,&cn);
  if(!cfg||!cn)return -1;if(cfg->configuration.bConfigurationValue!=hot.t.configuration)continue;
  for(ii=0;ii<64;ii++){
   struct usbd_desc_node *in=NULL;usbd_descriptors_t *f=c->a.parse(hot.device,cn,4,ii,&in);if(!f)return -1;
   if(f->interface.bInterfaceNumber!=hot.t.number||f->interface.bAlternateSetting!=hot.t.alternate||!in)continue;
   for(ei=0;ei<8;ei++){
    usbd_descriptors_t *ep=c->a.parse(hot.device,in,5,ei,NULL);if(!ep)break;
    if(ep->endpoint.bEndpointAddress==hot.t.in&&!hot.in&&c->a.open_pipe(hot.device,ep,&hot.in))return -1;
    if(ep->endpoint.bEndpointAddress==hot.t.out&&!hot.out&&c->a.open_pipe(hot.device,ep,&hot.out))return -1;
   }
   return hot.in&&hot.out?0:-1;
  }
 }
 return -1;
}
static void hot_close(void){
 int i,k,busy=1;
 if(!hot.c)return;
 if(hot.net)internet_close(hot.net);
 hot.net=NULL;pthread_mutex_lock(&hot.lock);hot.closing=1;pthread_mutex_unlock(&hot.lock);
 if(hot.in)hot.c->a.abort_pipe(hot.in);
 if(hot.out)hot.c->a.abort_pipe(hot.out);
 for(i=0;i<300&&busy;i++){
  pthread_mutex_lock(&hot.lock);busy=hot.tx_busy||(hot.asking&&!hot.asker_done);for(k=0;k<HOT_SLOTS;k++)busy|=hot.rx[k].pending&&!hot.rx[k].completed;pthread_mutex_unlock(&hot.lock);
  if(busy)pause_ms(NULL,5);
 }
 if(busy){puts("internet_cleanup=left_until_exit");return;}
 if(hot.asking)pthread_join(hot.asker,NULL);
 if(hot.in)hot.c->a.close_pipe(hot.in);
 if(hot.out)hot.c->a.close_pipe(hot.out);
 if(hot.device)hot.c->a.detach(hot.device);
 if(hot.connection)usb_disconnect_bounded(hot.c->a.disconnect,hot.connection,"internet");
 puts("internet_cleanup=done");hot.c=NULL;
}
/* after CarPlay's own pipes are open */
static void hot_open(struct context *c,const struct mmi_phone_snapshot *p){
 usbd_connect_parm_t m;struct internet_config f;int i,ready=0;void *s;const char *why="connect",*e;
 if(!hot_wanted()||!hot.chosen||hot.c)return;
 hot.phone=*p;if(pthread_mutex_init(&hot.lock,NULL))return;
 hot.c=c;hot.seed=(uint32_t)bulk_ms()*2654435761u|1;
 s=dlsym(c->library,"usbd_setup_bulk");if(!s)goto no;memcpy(&hot.bulk,&s,sizeof s);
 memset(&hot.filter,0xff,sizeof hot.filter);hot.filter.vendor=0x05ac;hot.filter.device=0x12a8;hot.filter.dclass=0xff;hot.filter.subclass=0xfd;hot.filter.protocol=1;
 hot.funcs.nentries=_USBDI_NFUNCS;hot.funcs.insertion=hot_inserted;hot.funcs.removal=hot_removed;
 memset(&m,0,sizeof m);m.path="/dev/io-usb/io-usb";m.vusb=USB_VERSION;m.vusbd=USBD_VERSION;m.ident=&hot.filter;m.funcs=&hot.funcs;m.connect_wait=1;
 if(c->a.connect(&m,&hot.connection))goto no;
 why="interface";for(i=0;i<50&&!ready;i++){pthread_mutex_lock(&hot.lock);ready=hot.ready&&!hot.removed;pthread_mutex_unlock(&hot.lock);if(!ready)pause_ms(NULL,10);}
 if(!ready)goto no;
 why="attach";if(c->a.attach(hot.connection,&hot.instance,0,&hot.device)||!hot.device)goto no;
 why="pipes";if(hot_pipes())goto no;
 why="memory";hot.tx=c->a.alloc_urb(NULL);hot.txbuf=c->a.alloc(HOT_BUFFER);if(!hot.tx||!hot.txbuf)goto no;
 for(i=0;i<HOT_SLOTS;i++){hot.rx[i].h=&hot;hot.rx[i].urb=c->a.alloc_urb(NULL);hot.rx[i].buf=c->a.alloc(HOT_BUFFER);if(!hot.rx[i].urb||!hot.rx[i].buf)goto no;}
 memset(&f,0,sizeof f);memcpy(f.mac,hot.mac,6);f.usb_out=hot_out;f.random=hot_random;
 e=getenv("MMI_INTERNET_PORT");f.port=e?(unsigned)atoi(e):80;e=getenv("MMI_INTERNET_RATE");f.rate=e?(uint32_t)atoi(e):100000;
 e=getenv("MMI_INTERNET_BUDGET");f.budget=e?(uint64_t)atoi(e):100000000u;f.auth1=getenv("MMI_EARTH_AUTH1");f.auth2=getenv("MMI_EARTH_AUTH2");
 why="proxy";if(!(hot.net=internet_open(&f,bulk_ms())))goto no;
 why="reads";for(i=0;i<HOT_SLOTS;i++)if(hot_queue(&hot.rx[i]))goto no;
 if(!pthread_create(&hot.asker,NULL,hot_ask,NULL))hot.asking=1;
 printf("internet=open port=%u\n",f.port);return;
no:printf("internet=no reason=%s\n",why);hot_close();
}
/* once a turn of the program's loop; never waits */
static void hot_step(void){
 int k,on,gone;uint64_t t;struct internet_status st;
 if(!hot.net||hot.failed)return;
 pthread_mutex_lock(&hot.lock);on=hot.carrier;gone=hot.removed||hot.tx_error;pthread_mutex_unlock(&hot.lock);
 for(k=0;k<HOT_SLOTS&&!gone;k++){
  struct hot_slot *s=&hot.rx[hot.head];int done;
  pthread_mutex_lock(&hot.lock);done=s->pending&&s->completed;pthread_mutex_unlock(&hot.lock);
  if(!done)break;
  if(s->error||(s->status&USBD_URB_STATUS_MASK)!=USBD_STATUS_CMP)gone=1;
  else{internet_usb_in(hot.net,s->buf,s->received);if(hot_queue(s))gone=1;}
  hot.head=(hot.head+1)%HOT_SLOTS;
 }
 t=bulk_ms();
 if(gone){hot.failed=1;internet_hotspot(hot.net,0);internet_step(hot.net,t,0);puts("internet=lost carplay=goes_on");return;}
 internet_hotspot(hot.net,on);internet_step(hot.net,t,0);
 internet_get(hot.net,&st);
 if(st.state!=hot.state||t-hot.said>=10000){hot.state=st.state;hot.said=t;
  printf("internet_state=%d hotspot=%d bytes=%lu opened=%u refused=%u failed=%u damaged=%u\n",(int)st.state,on,(unsigned long)st.proxy.bytes,st.proxy.opened,st.proxy.refused,st.proxy.failed,st.damaged);}
}
