/* SPDX-License-Identifier: GPL-3.0-or-later
 * The car's side of a wired Android Auto session. Message numbers and fields: aasdk's definitions (Copyright 2018 f1x.studio, GPL-3.0-or-later).
 * No threads, no clock, no USB in here: bytes in with aa_feed, bytes out through ops.send. */
#ifndef MMI_AA_SESSION_H
#define MMI_AA_SESSION_H
#include <stddef.h>
#include <stdint.h>
enum {AA_CONTROL,AA_INPUT,AA_SENSOR,AA_VIDEO,AA_MUSIC,AA_SPEECH,AA_SYSTEM,AA_MIC,AA_NAV,AA_CHANNELS};
enum {AA_KEY_HOME=3,AA_KEY_BACK=4,AA_KEY_UP=0x13,AA_KEY_DOWN=0x14,AA_KEY_LEFT=0x15,AA_KEY_RIGHT=0x16,AA_KEY_ENTER=0x17,AA_KEY_VOICE=0x54,
 AA_KEY_PLAY_PAUSE=0x55,AA_KEY_NEXT=0x57,AA_KEY_PREV=0x58,AA_KEY_PLAY=0x7e,AA_KEY_PAUSE=0x7f};
struct aa_ops {
 void *ctx;
 int (*send)(void *,const uint8_t *,size_t);                         /* 0: all of it went out */
 int (*video)(void *,const uint8_t *,size_t,uint64_t ts);            /* H.264 with start codes; the picture is acknowledged when this returns */
 void (*sound)(void *,int channel,const uint8_t *,size_t,uint64_t ts); /* 16 bit; music 48 kHz stereo, others 16 kHz mono */
 void (*sound_state)(void *,int channel,int on);
 void (*mic)(void *,int on);
 void (*event)(void *,const char *what,int value);                   /* for the page and the log; never personal data */
};
struct aa_settings {int air; /* over Wi-Fi: more may be on its way before we confirm it */ 
 int margin_w,margin_h;   /* the phone draws only the middle (800-margin_w)x(480-margin_h) of its 800x480 */
 int dpi,night,right_hand_drive;
 const char *cert_file,*key_file;
};
struct aa_session;
struct aa_session *aa_open(const struct aa_ops *,const struct aa_settings *);
int aa_begin(struct aa_session *);
/* 0 go on, 1 the phone said goodbye, -1 broken */
int aa_feed(struct aa_session *,const uint8_t *,size_t);
int aa_tick(struct aa_session *,uint64_t now_ms);
int aa_ready(const struct aa_session *);
int aa_key(struct aa_session *,int key,int down,uint64_t now_ms);
int aa_turn(struct aa_session *,int clicks,uint64_t now_ms);
int aa_night(struct aa_session *,int on);
/* 1: our picture is in front, 0: the MMI's own screens are */
int aa_front(struct aa_session *,int on);
int aa_mic_data(struct aa_session *,const uint8_t *,size_t,uint64_t ts_us);
/* the car can tell its place: asked once, when the phone wants the list of services */
void aa_offer_location(struct aa_session *,int can);
/* a ready SensorBatch with the place (gps_android); nothing goes out before the phone has asked for it */
int aa_location(struct aa_session *,const uint8_t *,size_t);
int aa_goodbye(struct aa_session *);
void aa_close(struct aa_session *);
#endif
