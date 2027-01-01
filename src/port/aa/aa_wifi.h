/* SPDX-License-Identifier: GPL-3.0-or-later
 * How wireless Android Auto starts: over a Bluetooth channel the car says where it listens and, when asked, which Wi-Fi to join.
 * Message numbers and fields follow LIVI (Lasse Heitgres, GPL-3.0-or-later). No sockets and no clock in here. */
#ifndef MMI_AA_WIFI_H
#define MMI_AA_WIFI_H
#include <stddef.h>
#include <stdint.h>
#define AA_WIFI_UUID "4de17a00-52cb-11e6-bdf4-0800200c9a66"
struct aa_wifi_net {const char *ip,*name,*password,*bssid;unsigned port,mhz;int security;}; /* 8 WPA2, 12 WPA/WPA2, 40 WPA2/WPA3 */
enum aa_wifi_state {AA_W_VERSION,AA_W_START,AA_W_TOLD,AA_W_JOINED,AA_W_REFUSED};
struct aa_wifi {const struct aa_wifi_net *net;int (*write)(void *,const uint8_t *,size_t);void *ctx;enum aa_wifi_state state;int status;unsigned n;uint8_t b[1028];};
int aa_wifi_begin(struct aa_wifi *,const struct aa_wifi_net *,int (*write)(void *,const uint8_t *,size_t),void *ctx);
int aa_wifi_feed(struct aa_wifi *,const uint8_t *,size_t);  /* 0 go on, -1 broken */
/* the phone did not answer the version question (the caller waits 5 s): say where we are all the same, as the reference does */
int aa_wifi_go_on(struct aa_wifi *);
void aa_wifi_end(struct aa_wifi *);
#endif
