/* SPDX-License-Identifier: GPL-3.0-or-later
 * Internet from an Android phone with USB debugging on, beside Android Auto on the same cable. Written from the public protocol description.
 * It can ask the phone for one thing only: "nc NAME PORT". There is no way to give it any other command, and the name may hold only
 * letters, digits, dots and dashes. One thread, nothing waits, memory fixed. The other side of proxy_ops, like inet_link. */
#ifndef ADB_LINK_H
#define ADB_LINK_H
#include "../inet_proxy.h"
enum adb_state {ADB_OFF,ADB_ASKING,ADB_WAITS_FOR_OWNER,ADB_ONLINE,ADB_BROKEN};
struct adb_config {
 void *ctx;
 int (*usb_out)(void *,const uint8_t *,size_t);                    /* one bulk OUT transfer: 1 = taken, 0 = not now, -1 = broken */
 void *sign_ctx;
 int (*sign)(void *sign_ctx,const uint8_t token[20],uint8_t out[256]);     /* 0 = done */
 const char *public_key;                                           /* text, see adb_key.h */
};
struct adb;
struct adb *adb_open(const struct adb_config *);
void adb_usb_in(struct adb *,const uint8_t *,size_t);              /* bytes of finished bulk IN transfers, in order */
int adb_room(const struct adb *);                                  /* 0: do not read the cable now, somebody is slow */
void adb_step(struct adb *);
enum adb_state adb_state(const struct adb *);
void adb_ops(struct adb *,struct proxy_ops *);
void adb_close(struct adb *);
int adb_name_ok(const char *host);
#endif
