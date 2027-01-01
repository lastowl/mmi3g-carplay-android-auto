/* SPDX-License-Identifier: GPL-3.0-or-later. An Android phone on the MMI's USB service: find it, ask it to become an accessory, then two bulk pipes. */
#ifndef MMI_AA_USB_H
#define MMI_AA_USB_H
#include <stddef.h>
#include <stdint.h>
struct aa_usb;
struct aa_usb *aa_usb_open(void);
/* Call often until it answers: 0 not yet, 1 the pipes are open, -1 it will not work (aa_usb_why). */
int aa_usb_connect(struct aa_usb *,uint64_t now_ms);
const char *aa_usb_why(const struct aa_usb *);
int aa_usb_stage(const struct aa_usb *);          /* 0 looking, 1 asked to switch, 2 open */
int aa_usb_send(void *usb,const uint8_t *,size_t); /* 0: all of it went out */
/* gives what has arrived to feed, in order; 0 nothing, 1 something, 2 feed said stop (*answer), -1 the phone is gone */
int aa_usb_read(struct aa_usb *,int (*feed)(void *,const uint8_t *,size_t),void *,int *answer);
/* a second pair of pipes for USB debugging: 0 open, -2 it is off on the phone, -1 no. Use these three from one thread only */
int aa_usb_debug_open(struct aa_usb *);
int aa_usb_debug_send(void *usb,const uint8_t *,size_t);  /* 1 taken, 0 not now, -1 broken */
int aa_usb_debug_read(struct aa_usb *,void (*feed)(void *,const uint8_t *,size_t),void *);
int aa_usb_found(const struct aa_usb *);
int aa_usb_restart_phone(struct aa_usb *);
int aa_usb_gone(struct aa_usb *);
void aa_usb_close(struct aa_usb *);
#endif
