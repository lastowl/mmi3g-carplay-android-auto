/* SPDX-License-Identifier: GPL-3.0-or-later
 * All of it together, for the program that holds the cable: USB transfers of the iPhone's hotspot interface in and out on
 * one side, a proxy on 127.0.0.1 on the other. One thread, nothing waits. Off unless opened. */
#ifndef INTERNET_H
#define INTERNET_H
#include "inet_link.h"
#include "earth_answers.h"
struct internet_config {
 void *ctx;
 uint8_t mac[6];                                    /* control request TETHER_GET_MAC */
 int (*usb_out)(void *,const uint8_t *,size_t);     /* one bulk OUT transfer: 1 = taken, 0 = not now, -1 = broken */
 uint32_t (*random)(void *);
 unsigned port;                                     /* of the proxy; 80 for Google Earth, 0 = any */
 uint32_t rate;uint64_t budget;                     /* as in struct proxy_limits */
 const char *auth1,*auth2;                          /* files, see earth_answers.h */
};
struct internet_status {enum inet_state state;struct proxy_numbers proxy;struct inet_numbers link;struct earth_numbers earth;unsigned damaged;};
struct internet;
struct internet *internet_open(const struct internet_config *,uint64_t now_ms);
void internet_hotspot(struct internet *,int on);              /* tether_carrier() of the control answer */
void internet_usb_in(struct internet *,const uint8_t *,size_t);/* one finished bulk IN transfer */
void internet_step(struct internet *,uint64_t now_ms,int carplay_busy);
void internet_get(const struct internet *,struct internet_status *);
void internet_close(struct internet *);
#endif
