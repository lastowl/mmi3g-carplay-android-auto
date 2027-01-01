/* SPDX-License-Identifier: GPL-3.0-only
 * One wireless CarPlay session: start over an open Bluetooth channel, then everything over Wi-Fi frames. The same code runs in
 * the car and, with other ends, on the Mac (wireless/home). */
#ifndef MMI_AIR_LIVE_H
#define MMI_AIR_LIVE_H
#include <stddef.h>
#include <stdint.h>
#include "receiver_session.h"
#include "gps/car_gps.h"
struct mmi_air_live {
 const char *identity_dir,*crypto,*settings;        /* settings: name= btmac= ssid= pass= channel= wpa3= */
 int bt_in,bt_out;                                  /* the Bluetooth channel, already open */
 unsigned char mac[6];void *link;                   /* Wi-Fi: 0 sent, 1 busy, -1 broken; poll hands over frames, -1 broken */
 int (*send)(void *,const unsigned char *,size_t);
 int (*poll)(void *,void (*)(void *,const unsigned char *,size_t),void *);
 const struct mmi_video_output *video;
 struct gps_reader *gps;int position;               /* the car's place for the phone; position as cp_wired_config.car_position */
 unsigned silent_ms;                                /* nothing at all from the phone for this long: it is gone */
 unsigned no_call_ms;                               /* it never came over Wi-Fi */
 const char *notes;                                 /* desk: folder with phone6.txt, gets announce.txt; else NULL */
 /* every step; stage: 0 Bluetooth, 1 Wi-Fi offered, 2 the phone called, 3 pictures. Not 0: end */
 int (*tick)(void *,uint64_t now,int stage,unsigned long frames);void *tick_ctx;
};
/* 0: a session that ended; 19 gone before a picture; 20 never called; 32 Wi-Fi broken; 49 Bluetooth; 52 receiver; 53 stopped before a picture */
int mmi_air_live(const struct mmi_air_live *,const char **ended);
#endif
