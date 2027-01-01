/* SPDX-License-Identifier: GPL-3.0-or-later. See inet_link.h */
#include "lwip/init.h"
#include "lwip/tcp.h"
#include "lwip/priv/tcp_priv.h"
#include "lwip/dns.h"
#include "lwip/dhcp.h"
#include "lwip/prot/dhcp.h"
#include "lwip/etharp.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#include "inet_link.h"
#define OUT 12
#define FRAME 1514
enum {IDLE,NAME,JOINING,OPEN,GONE};       /* GONE: no more from the phone; what has arrived can still be read */
struct link_conn {int stage;unsigned serial,port;struct tcp_pcb *pcb;struct pbuf *in;};
struct inet {
 struct netif n;struct inet_config c;int up,broken;struct inet_numbers num;
 struct link_conn l[INET_CONNECTIONS];
 struct {uint16_t size;uint8_t b[FRAME];} out[OUT];unsigned out_at,out_n;
};
static struct inet *me;static uint64_t clock_ms;static int started;static unsigned serials;
u32_t sys_now(void){return (u32_t)clock_ms;}
uint32_t inet_random(void){return me?me->c.random(me->c.ctx):0;}
static void flush(struct inet *s){
 int r;while(s->out_n&&!s->broken){
  r=s->c.frame_out(s->c.ctx,s->out[s->out_at].b,s->out[s->out_at].size);
  if(r<0)s->broken=1;
  if(r<=0)return;
  s->out_at=(s->out_at+1)%OUT;s->out_n--;s->num.out++;}
}
static err_t linkoutput(struct netif *n,struct pbuf *p){
 struct inet *s=n->state;unsigned k;u16_t size=(u16_t)(p->tot_len-ETH_PAD_SIZE);
 if(!s->up||s->broken)return ERR_IF;
 if(size>FRAME)return ERR_BUF;
 if(s->out_n==OUT)flush(s);
 if(s->out_n==OUT){s->num.dropped_out++;return ERR_MEM;} /* TCP and the questions send again by themselves */
 k=(s->out_at+s->out_n)%OUT;pbuf_copy_partial(p,s->out[k].b,size,ETH_PAD_SIZE);
 s->out[k].size=size;s->out_n++;flush(s);return ERR_OK;
}
static err_t link_init(struct netif *n){
 n->name[0]='p';n->name[1]='h';n->mtu=1500;n->hwaddr_len=6;n->flags=NETIF_FLAG_BROADCAST|NETIF_FLAG_ETHARP|NETIF_FLAG_ETHERNET;
 n->output=etharp_output;n->linkoutput=linkoutput;return ERR_OK;
}
struct inet *inet_open(const struct inet_config *c,uint64_t now){
 struct inet *s;if(me||!c||!c->frame_out||!c->random||c->mac[0]&1||!(s=calloc(1,sizeof *s)))return NULL;
 s->c=*c;me=s;clock_ms=now;if(!started){lwip_init();started=1;}else sys_restart_timeouts();
 if(!netif_add_noaddr(&s->n,s,link_init,ethernet_input)){me=NULL;free(s);return NULL;}
 memcpy(s->n.hwaddr,c->mac,6);netif_set_default(&s->n);return s;
}
static void let_go(struct link_conn *l){
 if(l->pcb){tcp_arg(l->pcb,NULL);tcp_recv(l->pcb,NULL);tcp_err(l->pcb,NULL);}
}
static void cut(struct link_conn *l){struct tcp_pcb *p=l->pcb;let_go(l);l->pcb=NULL;if(p)tcp_abort(p);if(l->stage!=IDLE)l->stage=GONE;}
void inet_cable(struct inet *s,int up){
 int i;if(!s||!up==!s->up)return;
 if(up){s->up=1;s->broken=0;netif_set_up(&s->n);netif_set_link_up(&s->n);if(dhcp_start(&s->n)!=ERR_OK)s->num.dropped_out++;return;}
 s->up=0;s->out_n=0;                       /* nothing below reaches the wire any more */
 for(i=0;i<INET_CONNECTIONS;i++)cut(&s->l[i]);
 dhcp_stop(&s->n);netif_set_addr(&s->n,NULL,NULL,NULL);netif_set_link_down(&s->n);netif_set_down(&s->n);
}
int inet_frame(void *v,const uint8_t *b,size_t n){
 struct inet *s=v;struct pbuf *p;
 if(!s||!s->up||!b||n<14||n>FRAME||!(p=pbuf_alloc(PBUF_RAW,(u16_t)(n+ETH_PAD_SIZE),PBUF_RAM))){if(s)s->num.dropped_in++;return 0;}
 s->num.in++;memset(p->payload,0,ETH_PAD_SIZE);memcpy((uint8_t *)p->payload+ETH_PAD_SIZE,b,n);
 if(s->n.input(p,&s->n)!=ERR_OK)pbuf_free(p);
 return 0;
}
void inet_step(struct inet *s,uint64_t now){
 struct dhcp *d=NULL;if(!s)return;
 if(now>clock_ms)clock_ms=now;
 flush(s);if(s->broken){inet_cable(s,0);return;}
 sys_check_timeouts();
 /* No answer until the owner has tapped Trust: keep asking every 2 seconds instead of waiting longer each time */
 if(s->up&&(d=netif_dhcp_data(&s->n))&&d->state==DHCP_STATE_SELECTING&&d->tries){s->num.address_asked++;d->tries=0;}
 if(s->up&&d&&d->state==DHCP_STATE_REQUESTING&&d->tries==2)d->tries=6; /* its offer was lost: start over soon */
}
enum inet_state inet_state(const struct inet *s){
 return !s||!s->up?INET_OFF:dhcp_supplied_address(&s->n)&&!ip4_addr_isany_val(*netif_ip4_gw(&s->n))?INET_READY:INET_ASKING;
}
/* ---- connections ---- */
static struct link_conn *of(void *v,int i){struct inet *s=v;return i>=0&&i<INET_CONNECTIONS?&s->l[i]:NULL;}
static void failed(void *v,err_t e){struct link_conn *l=v;(void)e;if(l){l->pcb=NULL;l->stage=GONE;}} /* lwIP has freed it */
static err_t received(void *v,struct tcp_pcb *p,struct pbuf *b,err_t e){
 struct link_conn *l=v;(void)p;(void)e;
 if(!b){l->stage=GONE;return ERR_OK;}
 if(l->in)pbuf_cat(l->in,b);else l->in=b;
 return ERR_OK;
}
static err_t joined(void *v,struct tcp_pcb *p,err_t e){struct link_conn *l=v;(void)p;(void)e;if(l&&l->stage==JOINING)l->stage=OPEN;return ERR_OK;}
static void join(struct link_conn *l,const ip_addr_t *a){
 l->pcb=ip4_addr_isany(a)||ip4_addr_ismulticast(a)||ip4_addr_isloopback(a)?NULL:tcp_new();
 if(!l->pcb){l->stage=GONE;return;}
 l->stage=JOINING;tcp_arg(l->pcb,l);tcp_recv(l->pcb,received);tcp_err(l->pcb,failed);
 if(tcp_connect(l->pcb,a,(u16_t)l->port,joined)!=ERR_OK)cut(l);
}
/* the answer may come after the connection was given up and its place used again: the number tells */
#define TICKET(s,i) ((void *)(uintptr_t)((s)->l[i].serial*INET_CONNECTIONS+(unsigned)(i)))
static void found(const char *h,const ip_addr_t *a,void *v){
 unsigned i=(unsigned)((uintptr_t)v%INET_CONNECTIONS);struct link_conn *l;(void)h;
 if(!me)return;
 l=&me->l[i];if(l->stage!=NAME||TICKET(me,i)!=v)return;
 if(a)join(l,a);else l->stage=GONE;
}
static int op_dial(void *v,int i,const char *h,unsigned port){
 struct inet *s=v;struct link_conn *l=of(v,i);ip_addr_t a;err_t e;
 if(!l||l->stage!=IDLE||inet_state(s)!=INET_READY||!port||port>65535||ip4addr_aton(h,&a))return -1; /* names only */
 l->serial=serials=(serials+1)&0xffffff;l->port=port;l->stage=NAME;
 e=dns_gethostbyname(h,&a,found,TICKET(s,i));
 if(e==ERR_OK)join(l,&a);else if(e!=ERR_INPROGRESS){l->stage=IDLE;return -1;}
 return 0;
}
static int op_state(void *v,int i){struct link_conn *l=of(v,i);return !l||l->stage==IDLE?-1:l->stage==OPEN||(l->stage==GONE&&l->in)?1:l->stage==GONE?-1:0;}
static int op_send(void *v,int i,const uint8_t *b,size_t n){
 struct link_conn *l=of(v,i);u16_t room;err_t e;
 if(!l||!l->pcb||(l->stage!=OPEN&&l->stage!=GONE))return -1;
 room=tcp_sndbuf(l->pcb);if(n>room)n=room;
 if(!n)return 0;
 e=tcp_write(l->pcb,b,(u16_t)n,TCP_WRITE_FLAG_COPY);if(e==ERR_MEM)return 0;
 if(e!=ERR_OK)return -1;
 tcp_output(l->pcb);return (int)n;
}
static int op_recv(void *v,int i,uint8_t *b,size_t n){
 struct link_conn *l=of(v,i);u16_t k;
 if(!l||l->stage==IDLE)return -1;
 if(!l->in)return l->stage==GONE?-1:0;
 if(!n)return 0;
 k=pbuf_copy_partial(l->in,b,(u16_t)(n>32768?32768:n),0);l->in=pbuf_free_header(l->in,k);
 if(l->pcb)tcp_recved(l->pcb,k);
 return k;
}
static void op_close(void *v,int i){
 struct link_conn *l=of(v,i);struct tcp_pcb *p;if(!l)return;
 p=l->pcb;let_go(l);l->pcb=NULL;
 if(p&&(l->in||(l->stage!=OPEN&&l->stage!=GONE)||tcp_close(p)!=ERR_OK))tcp_abort(p);
 if(l->in)pbuf_free(l->in);
 l->in=NULL;l->stage=IDLE;
}
void inet_ops(struct inet *s,struct proxy_ops *o){o->ctx=s;o->dial=op_dial;o->state=op_state;o->send=op_send;o->recv=op_recv;o->close=op_close;}
void inet_count(const struct inet *s,struct inet_numbers *n){if(s&&n)*n=s->num;}
void inet_close(struct inet *s){
 int i;struct tcp_pcb *p;if(!s)return;
 inet_cable(s,0);for(i=0;i<INET_CONNECTIONS;i++)op_close(s,i);
 while((p=tcp_active_pcbs)!=NULL)tcp_abort(p);
 while((p=tcp_tw_pcbs)!=NULL)tcp_abort(p);
 dhcp_cleanup(&s->n);netif_remove(&s->n);me=NULL;free(s);
}
