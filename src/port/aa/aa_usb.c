/* SPDX-License-Identifier: GPL-3.0-or-later. See aa_usb.h. The requests 51, 52 and 53 are Google's published Android Open Accessory protocol. */
#include "aa_usb.h"
#include "usb_bound.h"
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/usbdi.h>
#define SLOTS 8
#define PIECE 16384
#define SEEN 16
enum {LOOKING,ASKED,OPEN};
#define DEBUG_SLOTS 2
struct slot {struct aa_usb *u;struct usbd_urb *urb;unsigned char *buf;int pending,done,bad;unsigned n;uint32_t status;};
struct aa_usb {
 int (*connect)(usbd_connect_parm_t *,struct usbd_connection **);int (*disconnect)(struct usbd_connection *);
 int (*attach)(struct usbd_connection *,usbd_device_instance_t *,size_t,struct usbd_device **);int (*detach)(struct usbd_device *);
 usbd_device_descriptor_t *(*device)(struct usbd_device *,struct usbd_desc_node **);
 usbd_descriptors_t *(*parse)(struct usbd_device *,struct usbd_desc_node *,uint8_t,int,struct usbd_desc_node **);
 int (*open_pipe)(struct usbd_device *,usbd_descriptors_t *,struct usbd_pipe **);int (*close_pipe)(struct usbd_pipe *);int (*abort_pipe)(struct usbd_pipe *);int (*reset)(struct usbd_device *);
 struct usbd_urb *(*alloc_urb)(struct usbd_urb *);struct usbd_urb *(*free_urb)(struct usbd_urb *);void *(*alloc)(size_t);void (*free)(void *);
 int (*vendor)(struct usbd_urb *,uint32_t,uint16_t,uint16_t,uint16_t,uint16_t,void *,uint32_t);int (*bulk)(struct usbd_urb *,uint32_t,void *,uint32_t);
 int (*io)(struct usbd_urb *,struct usbd_pipe *,void (*)(struct usbd_urb *,struct usbd_pipe *,void *),void *,uint32_t);int (*status)(struct usbd_urb *,uint32_t *,uint32_t *);
 pthread_mutex_t lock;pthread_cond_t wake;struct usbd_connection *c;struct usbd_device *d;struct usbd_pipe *in,*out;
 usbd_device_ident_t ident;usbd_funcs_t funcs;
 struct {usbd_device_instance_t i;int here;} seen[SEEN];usbd_device_instance_t mine;
 struct slot rx[SLOTS];unsigned head;struct slot tx;
 struct usbd_device *dd;struct usbd_pipe *din,*dout;struct slot drx[DEBUG_SLOTS],dtx;unsigned dhead;int debug; /* USB debugging, only when wanted */
 int stage,gone,tries,found;uint64_t since,look_at,began;const char *why;
};
static struct aa_usb *one; /* the callbacks have no argument of their own */
static int same(const usbd_device_instance_t *a,const usbd_device_instance_t *b){return a->path==b->path&&a->devno==b->devno&&a->generation==b->generation;}
static int accessory(const usbd_device_instance_t *i){return i->ident.vendor==0x18d1&&(i->ident.device==0x2d00||i->ident.device==0x2d01);}
static void inserted(struct usbd_connection *c,usbd_device_instance_t *i){
 struct aa_usb *u=one;int k,at=-1;(void)c;if(!u)return;
 pthread_mutex_lock(&u->lock);
 for(k=0;k<SEEN;k++){if(u->seen[k].here&&same(&u->seen[k].i,i)){at=-2;break;}if(!u->seen[k].here&&at==-1)at=k;}
 if(at>=0){u->seen[at].i=*i;u->seen[at].here=1;}
 pthread_mutex_unlock(&u->lock);
}
static void removed(struct usbd_connection *c,usbd_device_instance_t *i){
 struct aa_usb *u=one;int k;(void)c;if(!u)return;
 pthread_mutex_lock(&u->lock);
 for(k=0;k<SEEN;k++)if(u->seen[k].here&&same(&u->seen[k].i,i))u->seen[k].here=0;
 if(u->stage==OPEN&&same(&u->mine,i)){u->gone=1;pthread_cond_broadcast(&u->wake);}
 pthread_mutex_unlock(&u->lock);
}
static void arrived(struct usbd_urb *urb,struct usbd_pipe *p,void *v){
 struct slot *s=v;struct aa_usb *u=s->u;uint32_t st=0,n=0;int rc=u->status(urb,&st,&n);(void)p;
 pthread_mutex_lock(&u->lock);
 s->n=n;s->status=st;s->bad=rc||(st&USBD_URB_STATUS_MASK)!=USBD_STATUS_CMP;s->done=1;
 pthread_cond_broadcast(&u->wake);pthread_mutex_unlock(&u->lock);
}
static void nap(unsigned ms){struct timespec t={ms/1000,(long)(ms%1000)*1000000L};nanosleep(&t,NULL);}
struct aa_usb *aa_usb_open(void){
 struct aa_usb *u=calloc(1,sizeof *u);void *l;usbd_connect_parm_t p;
 if(!u)return NULL;
 l=dlopen("/lib/libusbdi.so.2",RTLD_NOW|RTLD_LOCAL);if(!l){puts("android_usb=no_library");free(u);return NULL;}
#define FN(f,n) do{void *s=dlsym(l,n);if(!s){printf("android_usb=missing %s\n",n);free(u);return NULL;}memcpy(&u->f,&s,sizeof s);}while(0)
 FN(connect,"usbd_connect");FN(disconnect,"usbd_disconnect");FN(attach,"usbd_attach");FN(detach,"usbd_detach");FN(device,"usbd_device_descriptor");FN(parse,"usbd_parse_descriptors");
 FN(open_pipe,"usbd_open_pipe");FN(close_pipe,"usbd_close_pipe");FN(abort_pipe,"usbd_abort_pipe");FN(alloc_urb,"usbd_alloc_urb");FN(free_urb,"usbd_free_urb");FN(alloc,"usbd_alloc");
 FN(free,"usbd_free");FN(vendor,"usbd_setup_vendor");FN(bulk,"usbd_setup_bulk");FN(io,"usbd_io");FN(status,"usbd_urb_status");
#undef FN
 {void *s=dlsym(l,"usbd_reset_device");if(s)memcpy(&u->reset,&s,sizeof s);} /* only used to wake a silent phone: may be missing */
 pthread_mutex_init(&u->lock,NULL);pthread_cond_init(&u->wake,NULL);one=u;
 memset(&u->ident,0xff,sizeof u->ident);u->funcs.nentries=_USBDI_NFUNCS;u->funcs.insertion=inserted;u->funcs.removal=removed;
 memset(&p,0,sizeof p);p.path="/dev/io-usb/io-usb";p.vusb=USB_VERSION;p.vusbd=USBD_VERSION;p.ident=&u->ident;p.funcs=&u->funcs;p.connect_wait=2;
 if(u->connect(&p,&u->c)||!u->c){puts("android_usb=no_service");one=NULL;free(u);return NULL;}
 return u;
}
const char *aa_usb_why(const struct aa_usb *u){return u->why?u->why:"none";}
int aa_usb_stage(const struct aa_usb *u){return u->stage;}
/* one control request on the whole device, with a time limit */
static int ask(struct aa_usb *u,struct usbd_pipe *p,struct usbd_urb *urb,unsigned char *b,int in,unsigned request,unsigned index,unsigned n){
 uint32_t st=0,got=0;
 if(u->vendor(urb,(n?(in?URB_DIR_IN:URB_DIR_OUT):URB_DIR_NONE)|(in?URB_SHORT_XFER_OK:0),(uint16_t)request,USB_TYPE_VENDOR|USB_RECIPIENT_DEVICE,0,(uint16_t)index,n?b:NULL,n))return -1;
 if(u->io(urb,p,NULL,NULL,1000)||u->status(urb,&st,&got)||(st&USBD_URB_STATUS_MASK)!=USBD_STATUS_CMP)return -1;
 return (int)got;
}
/* 1 asked to switch, 0 not an Android phone (or it does not want to), -1 could not be asked */
static int switch_one(struct aa_usb *u,const usbd_device_instance_t *who){
 static const char *const text[6]={"Android","Android Auto","Android Auto","2.0.1","https://www.android.com/auto/","MMI3G"};
 usbd_device_instance_t i;struct usbd_device *d=NULL;struct usbd_pipe *p=NULL;struct usbd_urb *urb=NULL;unsigned char *b=NULL;usbd_descriptors_t *x;int k,n,rc=-1,version;
 memset(&i,0xff,sizeof i);i.path=who->path;i.devno=who->devno;i.generation=who->generation;
 if(u->attach(u->c,&i,0,&d)||!d)return -1;
 x=u->parse(d,NULL,USB_DESC_DEVICE,0,NULL);
 if(!x||u->open_pipe(d,x,&p)||!p||!(urb=u->alloc_urb(NULL))||!(b=u->alloc(256)))goto out;
 memset(b,0,2);n=ask(u,p,urb,b,1,51,0,2);version=n==2?b[0]|b[1]<<8:0;
 printf("android_accessory_protocol=%d\n",version);
 if(version<1||version>16){rc=n<0?-1:0;goto out;}
 for(k=0;k<6;k++){size_t z=strlen(text[k])+1;memcpy(b,text[k],z);if(ask(u,p,urb,b,0,52,(unsigned)k,(unsigned)z)<0)goto out;}
 /* the phone may leave the bus before it has answered this one */
 n=ask(u,p,urb,b,0,53,0,0);printf("android_switch=asked rc=%d\n",n<0?-1:0);rc=1;
out:
 if(p)u->close_pipe(p);
 if(urb)u->free_urb(urb);
 if(b)u->free(b);
 u->detach(d);return rc;
}
/* a phone: the photo or file interface, debugging, or the makers' own file interface with a maker we know. The car's modem (1bc7) and hubs are none of these. */
static int looks_like_phone(struct aa_usb *u,const usbd_device_instance_t *who){
 static const uint16_t makers[]={0x18d1,0x2717,0x04e8,0x22b8,0x2a70,0x22d9,0x12d1,0x0fce,0x1004,0x0bb4,0x2d95,0x19d2,0x2ae5,0x0e8d,0x339b,0x0b05,0x17ef,0x1bbb,0x0421,0x2e04,0x05c6};
 usbd_device_instance_t i;struct usbd_device *d=NULL;struct usbd_desc_node *root=NULL,*cn,*in;usbd_device_descriptor_t *dd;usbd_descriptors_t *x;int a,b,yes=0;unsigned m,known=0;
 if(who->ident.vendor==0x05ac||who->ident.vendor==0x1bc7||who->ident.dclass==9)return 0;
 for(m=0;m<sizeof makers/sizeof *makers;m++)if(makers[m]==who->ident.vendor)known=1;
 memset(&i,0xff,sizeof i);i.path=who->path;i.devno=who->devno;i.generation=who->generation;
 if(u->attach(u->c,&i,0,&d)||!d)return 0;
 dd=u->device(d,&root);
 for(a=0;dd&&root&&a<4&&!yes;a++){
  cn=NULL;x=u->parse(d,root,USB_DESC_CONFIGURATION,a,&cn);if(!x||!cn)break;
  for(b=0;b<32&&!yes;b++){unsigned c,s,q;
   in=NULL;x=u->parse(d,cn,USB_DESC_INTERFACE,b,&in);if(!x)break;
   c=x->interface.bInterfaceClass;s=x->interface.bInterfaceSubClass;q=x->interface.bInterfaceProtocol;
   yes=(c==6&&s==1)||(c==0xff&&s==0x42&&q==1)||(c==0xff&&s==0xff&&!q&&known);
  }
 }
 u->detach(d);return yes;
}
static int queue_on(struct aa_usb *u,struct usbd_pipe *p,struct slot *s){
 int rc;s->done=s->bad=0;s->n=0;
 if(u->bulk(s->urb,URB_DIR_IN|URB_SHORT_XFER_OK,s->buf,PIECE))return -1;
 s->pending=1;rc=u->io(s->urb,p,arrived,s,USBD_TIME_INFINITY);if(rc)s->pending=0;return rc;
}
static int queue(struct aa_usb *u,struct slot *s){return queue_on(u,u->in,s);}
static int open_pipes(struct aa_usb *u,const usbd_device_instance_t *who){
 struct usbd_desc_node *root=NULL,*cn,*in;usbd_descriptors_t *x,*rx=NULL,*tx=NULL;usbd_device_instance_t i=*who;int b,e,k;
 if(u->attach(u->c,&i,0,&u->d)||!u->d)return -1;
 if(!u->device(u->d,&root)||!root)return -1;
 cn=NULL;x=u->parse(u->d,root,USB_DESC_CONFIGURATION,0,&cn);if(!x||!cn)return -1;
 for(b=0;b<8&&!(rx&&tx);b++){
  in=NULL;x=u->parse(u->d,cn,USB_DESC_INTERFACE,b,&in);if(!x||!in)break;
  if(x->interface.bInterfaceClass!=0xff||x->interface.bInterfaceSubClass!=0xff)continue;
  rx=tx=NULL;
  for(e=0;e<8;e++){x=u->parse(u->d,in,USB_DESC_ENDPOINT,e,NULL);if(!x)break;if((x->endpoint.bmAttributes&3)!=2)continue;if(x->endpoint.bEndpointAddress&128)rx=x;else tx=x;}
 }
 if(!rx||!tx||u->open_pipe(u->d,rx,&u->in)||u->open_pipe(u->d,tx,&u->out))return -1;
 for(k=0;k<SLOTS;k++){u->rx[k].u=u;if(!(u->rx[k].urb=u->alloc_urb(NULL))||!(u->rx[k].buf=u->alloc(PIECE)))return -1;}
 u->tx.u=u;if(!(u->tx.urb=u->alloc_urb(NULL))||!(u->tx.buf=u->alloc(PIECE)))return -1;
 pthread_mutex_lock(&u->lock);u->mine=*who;u->stage=OPEN;u->gone=0;pthread_mutex_unlock(&u->lock);
 for(k=0;k<SLOTS;k++)if(queue(u,&u->rx[k]))return -1;
 return 0;
}
/* the debugging interface as DEVICE shows it: 0 found */
static int debug_find(struct aa_usb *u,struct usbd_device *d,unsigned *config,unsigned *number,usbd_descriptors_t **rx,usbd_descriptors_t **tx){
 struct usbd_desc_node *root=NULL,*cn=NULL,*in;usbd_descriptors_t *x;int b,e;
 if(!u->device(d,&root)||!root)return -1;
 x=u->parse(d,root,USB_DESC_CONFIGURATION,0,&cn);if(!x||!cn)return -1;
 *config=x->configuration.bConfigurationValue;
 for(b=0;b<8;b++){
  in=NULL;x=u->parse(d,cn,USB_DESC_INTERFACE,b,&in);if(!x||!in)break;
  if(x->interface.bInterfaceClass!=0xff||x->interface.bInterfaceSubClass!=0x42||x->interface.bInterfaceProtocol!=1)continue;
  *number=x->interface.bInterfaceNumber;*rx=*tx=NULL;
  for(e=0;e<8;e++){x=u->parse(d,in,USB_DESC_ENDPOINT,e,NULL);if(!x)break;if((x->endpoint.bmAttributes&3)!=2)continue;if(x->endpoint.bEndpointAddress&128)*rx=x;else *tx=x;}
  if(*rx&&*tx)return 0;
 }
 return -1;
}
/* Android's USB debugging beside Android Auto on the same phone. The USB service hands out each interface by itself, so this one is
 * attached on its own. 0 = open. Never a reason to end Android Auto */
int aa_usb_debug_open(struct aa_usb *u){
 usbd_descriptors_t *rx=NULL,*tx=NULL;usbd_device_instance_t i;unsigned config=0,number=0;int k,rc;
 if(u->stage!=OPEN||u->dd)return -1;
 if(debug_find(u,u->d,&config,&number,&rx,&tx))return -2; /* debugging is off on the phone */
 i=u->mine;i.config=config;i.iface=number;i.alternate=0;
 rc=u->attach(u->c,&i,0,&u->dd);if(rc||!u->dd){printf("android_debug=attach rc=%d interface=%u\n",rc,number);u->dd=NULL;return -1;}
 if(debug_find(u,u->dd,&config,&number,&rx,&tx))return -1;
 if((rc=u->open_pipe(u->dd,rx,&u->din))){printf("android_debug=pipe_in rc=%d\n",rc);u->din=NULL;return -1;}
 if((rc=u->open_pipe(u->dd,tx,&u->dout))){printf("android_debug=pipe_out rc=%d\n",rc);u->dout=NULL;return -1;}
 for(k=0;k<DEBUG_SLOTS;k++){u->drx[k].u=u;if(!(u->drx[k].urb=u->alloc_urb(NULL))||!(u->drx[k].buf=u->alloc(PIECE)))return -1;}
 u->dtx.u=u;if(!(u->dtx.urb=u->alloc_urb(NULL))||!(u->dtx.buf=u->alloc(PIECE)))return -1;
 for(k=0;k<DEBUG_SLOTS;k++)if(queue_on(u,u->din,&u->drx[k]))return -1;
 u->debug=1;return 0;
}
int aa_usb_debug_send(void *v,const uint8_t *b,size_t n){
 struct aa_usb *u=v;struct slot *s=&u->dtx;int done;
 if(!u->debug||!n||n>PIECE||aa_usb_gone(u))return -1;
 pthread_mutex_lock(&u->lock);done=s->done;pthread_mutex_unlock(&u->lock);
 if(s->pending){if(!done)return 0;s->pending=0;if(s->bad)return -1;}
 memcpy(s->buf,b,n);s->done=s->bad=0;
 if(u->bulk(s->urb,URB_DIR_OUT,s->buf,(uint32_t)n))return -1;
 s->pending=1;if(u->io(s->urb,u->dout,arrived,s,USBD_TIME_INFINITY)){s->pending=0;return -1;}
 return 1;
}
/* 1 something, 0 nothing, -1 ended */
int aa_usb_debug_read(struct aa_usb *u,void (*feed)(void *,const uint8_t *,size_t),void *ctx){
 struct slot *s=&u->drx[u->dhead];int done;if(!u->debug||aa_usb_gone(u))return -1;
 pthread_mutex_lock(&u->lock);done=s->pending&&s->done;pthread_mutex_unlock(&u->lock);
 if(!done)return 0;
 s->pending=0;if(s->bad)return -1;
 if(s->n)feed(ctx,s->buf,s->n);
 if(queue_on(u,u->din,s))return -1;
 u->dhead=(u->dhead+1)%DEBUG_SLOTS;return 1;
}
int aa_usb_connect(struct aa_usb *u,uint64_t now){
 usbd_device_instance_t all[SEEN];int k,n=0,rc;
 if(u->stage==OPEN)return 1;
 if(u->why)return -1;
 if(!u->began)u->began=now;
 if(now<u->look_at)return 0;
 u->look_at=now+250;
 pthread_mutex_lock(&u->lock);for(k=0;k<SEEN;k++)if(u->seen[k].here)all[n++]=u->seen[k].i;pthread_mutex_unlock(&u->lock);
 for(k=0;k<n;k++)if(accessory(&all[k])){
  /* a moment for the phone's own side of it */
  if(!u->since){u->since=now;return 0;}
  if(u->stage==LOOKING&&now-u->since<300)return 0;
  u->found=u->stage==LOOKING;
  if(!open_pipes(u,&all[k])){printf("android_accessory=open after_ms=%lu found=%d\n",(unsigned long)(now-u->began),u->found);return 1;}
  u->why="accessory_pipes";return -1;
 }
 u->since=0;
 if(u->stage==ASKED&&now-u->began<8000)return 0;
 if(u->tries>=3){u->why=u->stage==ASKED?"phone_did_not_switch":"phone_has_no_android_auto";return -1;}
 for(k=0;k<n;k++)if(looks_like_phone(u,&all[k])){
  u->tries++;rc=switch_one(u,&all[k]);u->began=now;
  if(rc==1)u->stage=ASKED;else u->look_at=now+1500;
  return 0;
 }
 if(now-u->began>15000){u->why=u->stage==ASKED?"phone_did_not_come_back":"no_android_phone";return -1;}
 return 0;
}
/* time left in ms, waiting on the condition; the lock is held */
static int wait_done(struct aa_usb *u,struct slot *s,unsigned ms){
 struct timespec t;clock_gettime(CLOCK_REALTIME,&t);t.tv_sec+=ms/1000;t.tv_nsec+=(long)(ms%1000)*1000000L;if(t.tv_nsec>=1000000000L){t.tv_sec++;t.tv_nsec-=1000000000L;}
 while(!s->done&&!u->gone)if(pthread_cond_timedwait(&u->wake,&u->lock,&t))break;
 return s->done;
}
int aa_usb_send(void *v,const uint8_t *b,size_t n){
 struct aa_usb *u=v;struct slot *s=&u->tx;
 while(n){size_t k=n>PIECE?PIECE:n;int ok;
  if(aa_usb_gone(u)||u->stage!=OPEN||s->pending)return -1;
  memcpy(s->buf,b,k);s->done=s->bad=0;
  if(u->bulk(s->urb,URB_DIR_OUT,s->buf,(uint32_t)k))return -1;
  s->pending=1;if(u->io(s->urb,u->out,arrived,s,USBD_TIME_INFINITY)){s->pending=0;return -1;}
  pthread_mutex_lock(&u->lock);ok=wait_done(u,s,2000);if(ok)s->pending=0;pthread_mutex_unlock(&u->lock);
  if(!ok){puts("android_usb=send_stuck");return -1;} /* pending stays 1: aa_usb_close takes it back */
  if(s->bad||s->n!=k){printf("android_usb=send_failed status=%08lx\n",(unsigned long)s->status);return -1;}
  b+=k;n-=k;
 }
 return 0;
}
/* The phone was in accessory mode already, not because we asked just now */
int aa_usb_found(const struct aa_usb *u){return u->found;}
/* A phone that ended Android Auto but was not unplugged stays in accessory mode and never answers again (Mi 9).
 * A reset of its port takes it out; then it can be asked as if it was plugged in. 0 = it left the bus. */
int aa_usb_restart_phone(struct aa_usb *u){
 int k,rc;if(!u->reset||!u->d)return -1;
 rc=u->reset(u->d);for(k=0;k<300&&!aa_usb_gone(u);k++)nap(10);
 printf("android_usb=reset rc=%d left=%d\n",rc,aa_usb_gone(u));return aa_usb_gone(u)?0:-1;
}
int aa_usb_gone(struct aa_usb *u){int g;pthread_mutex_lock(&u->lock);g=u->gone;pthread_mutex_unlock(&u->lock);return g;}
int aa_usb_read(struct aa_usb *u,int (*feed)(void *,const uint8_t *,size_t),void *ctx,int *answer){
 int any=0,k;
 for(k=0;k<SLOTS;k++){struct slot *s=&u->rx[u->head];int done;
  pthread_mutex_lock(&u->lock);done=s->pending&&s->done;pthread_mutex_unlock(&u->lock);
  if(!done){if(!any&&aa_usb_gone(u))return -1;break;}
  s->pending=0;any=1;
  if(s->bad){if(!aa_usb_gone(u))printf("android_usb=read_failed status=%08lx\n",(unsigned long)s->status);return -1;}
  if(s->n&&(*answer=feed(ctx,s->buf,s->n)))return 2;
  if(queue(u,s)){if(!aa_usb_gone(u))puts("android_usb=read_queue");return -1;}
  u->head=(u->head+1)%SLOTS;
 }
 return any;
}
void aa_usb_close(struct aa_usb *u){
 int k,i,left=0,rc=0;if(!u)return;
 if(u->in)u->abort_pipe(u->in);
 if(u->out&&u->tx.pending)u->abort_pipe(u->out);
 if(u->din)u->abort_pipe(u->din);
 if(u->dout&&u->dtx.pending)u->abort_pipe(u->dout);
 for(i=0;i<100;i++){ /* what was queued must have come back before its memory goes */
  left=0;pthread_mutex_lock(&u->lock);
  for(k=0;k<SLOTS;k++)if(u->rx[k].pending&&!u->rx[k].done)left++;
  if(u->tx.pending&&!u->tx.done)left++;
  for(k=0;k<DEBUG_SLOTS;k++)if(u->drx[k].pending&&!u->drx[k].done)left++;
  if(u->dtx.pending&&!u->dtx.done)left++;
  pthread_mutex_unlock(&u->lock);if(!left)break;nap(10);
 }
 if(left){printf("android_usb_cleanup=kept_until_exit left=%d\n",left);return;}
 if(u->in)rc|=u->close_pipe(u->in);
 if(u->out)rc|=u->close_pipe(u->out);
 for(k=0;k<SLOTS;k++){if(u->rx[k].urb)u->free_urb(u->rx[k].urb);if(u->rx[k].buf)u->free(u->rx[k].buf);}
 if(u->din)rc|=u->close_pipe(u->din);
 if(u->dout)rc|=u->close_pipe(u->dout);
 for(k=0;k<DEBUG_SLOTS;k++){if(u->drx[k].urb)u->free_urb(u->drx[k].urb);if(u->drx[k].buf)u->free(u->drx[k].buf);}
 if(u->dtx.urb)u->free_urb(u->dtx.urb);
 if(u->dtx.buf)u->free(u->dtx.buf);
 if(u->tx.urb)u->free_urb(u->tx.urb);
 if(u->tx.buf)u->free(u->tx.buf);
 if(u->dd)rc|=u->detach(u->dd);
 if(u->d)rc|=u->detach(u->d);
 one=NULL;rc|=usb_disconnect_bounded(u->disconnect,u->c,"android");
 printf("android_usb_cleanup=%d\n",rc);
 if(!usb_disconnect_hung())free(u);
}
