/* SPDX-License-Identifier: GPL-3.0-or-later
 * Wireless build only: the phone on the cable or, with MMI_ANDROID_AIR="our address:port", over the network. Same calls for aa_live.c. */
#ifndef MMI_AA_LINK_H
#define MMI_AA_LINK_H
#include "aa_net.h"
#include "aa_air.h"
static int link_air;static uint64_t link_since;static const char *link_said;static char link_ip[16];static unsigned link_port;
#define LINK_NET(u) ((struct aa_net *)(void *)(u))
static struct aa_usb *link_open(void){
 const char *e=getenv("MMI_ANDROID_AIR"),*c=e?strrchr(e,':'):NULL;char ip[16];
 link_air=0;link_since=0;link_said=NULL;if(!e||!*e)return aa_usb_open();
 if(!c||c==e||c-e>15){puts("android_net=bad_address");return NULL;}
 memcpy(ip,e,(size_t)(c-e));ip[c-e]=0;link_air=1;snprintf(link_ip,sizeof link_ip,"%s",ip);link_port=(unsigned)atoi(c+1);return (struct aa_usb *)(void *)aa_net_listen(ip,link_port);}
static int link_connect(struct aa_usb *u,uint64_t now){int r;if(!link_air)return aa_usb_connect(u,now);
 if(!link_since){link_since=now;if(aab_open(link_ip,link_port,now)){link_said=aab.why;return -1;}} /* we listen already: only now the phone hears about it */
 r=aa_net_connect(LINK_NET(u),now);if(!r&&aab_step(now)){link_said=aab.why;return -1;}if(!r&&now-link_since>90000){link_said="phone_did_not_call";return -1;}return r;}
static const char *link_why(const struct aa_usb *u){return !link_air?aa_usb_why(u):link_said?link_said:aa_net_why((const struct aa_net *)(const void *)u);}
static int link_stage(const struct aa_usb *u){return link_air?aab.w.state>=AA_W_TOLD:aa_usb_stage(u);}
static int link_send(void *u,const uint8_t *b,size_t n){return link_air?aa_net_send(u,b,n):aa_usb_send(u,b,n);}
static int link_read(struct aa_usb *u,int (*f)(void *,const uint8_t *,size_t),void *c,int *a){if(!link_air)return aa_usb_read(u,f,c,a);{static unsigned often;struct timespec t;if(!(++often&63)){clock_gettime(CLOCK_MONOTONIC,&t);aab_step((uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000);}}return aa_net_read(LINK_NET(u),f,c,a);}
static int link_found(const struct aa_usb *u){return link_air?0:aa_usb_found(u);}
static int link_restart(struct aa_usb *u){return link_air?-1:aa_usb_restart_phone(u);}
static int link_gone(struct aa_usb *u){return link_air?aa_net_gone(LINK_NET(u)):aa_usb_gone(u);}
static void link_close(struct aa_usb *u){if(link_air){aab_close();aa_net_close(LINK_NET(u));}else aa_usb_close(u);}
/* the phone's internet comes through USB debugging: there is none over the air */
static void link_net_start(struct aa_usb *u){if(!link_air)android_net_start(u);}
#define aa_usb_open link_open
#define aa_usb_connect link_connect
#define aa_usb_why link_why
#define aa_usb_stage link_stage
#define aa_usb_send link_send
#define aa_usb_read link_read
#define aa_usb_found link_found
#define aa_usb_restart_phone link_restart
#define aa_usb_gone link_gone
#define aa_usb_close link_close
#define android_net_start link_net_start
#endif
