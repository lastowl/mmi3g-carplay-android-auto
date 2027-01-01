/* SPDX-License-Identifier: GPL-3.0-or-later
 * The Android phone's internet for the MMI, on a thread of its own beside Android Auto. Off unless MMI_INTERNET=1 and MMI_ANDROID_DEBUG=1.
 * Whatever fails here means "no internet", never "no Android Auto". */
#ifndef ANDROID_NET_H
#define ANDROID_NET_H
struct aa_usb;
void android_net_start(struct aa_usb *); /* as often as you like; works once per phone */
void android_net_stop(void);             /* before aa_usb_close() */
#endif
