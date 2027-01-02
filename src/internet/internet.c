/* SPDX-License-Identifier: GPL-3.0-or-later. See internet.h */
#include "internet.h"
#include "tether_usb.h"
#include "online_mark.h"
#include <stdlib.h>
#include <string.h>
#define SERVER "kh.google.com"
#define HERE "127.0.0.1" /* how the changed map program names us */
struct internet {struct inet *link;struct earth *earth;struct proxy *proxy;unsigned damaged;int on;};
struct internet *internet_open(const struct internet_config *c,uint64_t now){
 static const char *const hosts[]={SERVER,HERE,"github.com","release-assets.githubusercontent.com","objects.githubusercontent.com",NULL};
 struct internet *s;struct inet_config ic;struct earth_config ec;struct proxy_ops ops;struct proxy_limits lim;unsigned i;
 if(!c||!c->usb_out||!c->random||!(s=calloc(1,sizeof *s)))return NULL;
 memset(&ic,0,sizeof ic);ic.ctx=c->ctx;for(i=0;i<6;i++)ic.mac[i]=c->mac[i];
 ic.frame_out=c->usb_out;ic.random=c->random;
 if(!(s->link=inet_open(&ic,now)))goto bad;
 memset(&ec,0,sizeof ec);inet_ops(s->link,&ec.net);ec.own=INET_OWN;ec.server=SERVER;ec.name=HERE;ec.auth1=c->auth1;ec.auth2=c->auth2;
 if(!(s->earth=earth_open(&ec)))goto bad;
 memset(&lim,0,sizeof lim);lim.hosts=hosts;lim.rate=c->rate;lim.budget=c->budget;earth_ops(s->earth,&ops);
 if(!(s->proxy=proxy_open(c->port,&ops,&lim)))goto bad;
 return s;
bad:internet_close(s);return NULL;
}
void internet_hotspot(struct internet *s,int on){if(s)inet_cable(s->link,on);}
void internet_usb_in(struct internet *s,const uint8_t *b,size_t n){if(s&&tether_receive(b,n,inet_frame,s->link)<0)s->damaged++;}
void internet_step(struct internet *s,uint64_t now,int busy){
 int on,i;if(!s)return;
 inet_step(s->link,now);on=inet_state(s->link)==INET_READY;
 if(on!=s->on){s->on=on;proxy_link(s->proxy,on);}
 online_mark(on,now);   /* only on a change: "down" ends every connection, answers too */
proxy_hold(s->proxy,busy);
 if(!busy)earth_step(s->earth,now,on);
 for(i=0;i<4&&proxy_step(s->proxy,now);i++);   /* a little at a time: the picture goes first */
}
void internet_get(const struct internet *s,struct internet_status *t){
 if(!s||!t)return;
 t->state=inet_state(s->link);proxy_count(s->proxy,&t->proxy);inet_count(s->link,&t->link);earth_count(s->earth,&t->earth);t->damaged=s->damaged;
}
void internet_close(struct internet *s){if(!s)return;online_mark(0,0);proxy_close(s->proxy);earth_close(s->earth);inet_close(s->link);free(s);}
