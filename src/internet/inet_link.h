/* SPDX-License-Identifier: GPL-3.0-or-later
 * Internet from the phone: an IPv4 client over Ethernet frames that the owner carries. Own copy of lwIP, apart from
 * CarPlay's. One thread, nothing waits: feed frames with inet_frame(), call inet_step() often. Only one at a time.
 * Fits tether_receive() on the way in and struct proxy_ops on the way out. */
#ifndef INET_LINK_H
#define INET_LINK_H
#include "inet_proxy.h"
#define INET_CONNECTIONS (PROXY_CONNECTIONS+1)  /* the last one is for our own requests */
#define INET_OWN PROXY_CONNECTIONS
struct inet_config {
 void *ctx;
 uint8_t mac[6];                                       /* the phone's answer to TETHER_GET_MAC */
 int (*frame_out)(void *,const uint8_t *,size_t);      /* 1 = taken, 0 = not now, -1 = broken (as if the cable went) */
 uint32_t (*random)(void *);                           /* real random numbers: ports, sequence numbers, questions */
};
enum inet_state {INET_OFF,INET_ASKING,INET_READY};     /* no cable or hotspot / asking for an address / usable */
struct inet_numbers {unsigned in,out,dropped_in,dropped_out,address_asked;};
struct inet;
struct inet *inet_open(const struct inet_config *,uint64_t now_ms);  /* NULL = one is open already, or no memory */
void inet_cable(struct inet *,int up);                 /* hotspot interface on or off. Starts as off; off ends every connection */
int inet_frame(void *inet,const uint8_t *,size_t);     /* one frame from the phone; always 0: a bad one is dropped */
void inet_step(struct inet *,uint64_t now_ms);
enum inet_state inet_state(const struct inet *);
void inet_ops(struct inet *,struct proxy_ops *);
void inet_count(const struct inet *,struct inet_numbers *);
void inet_close(struct inet *);
#endif
