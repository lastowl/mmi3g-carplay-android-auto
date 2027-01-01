/* SPDX-License-Identifier: GPL-3.0-or-later
 * The MMI's own key for the phone's "Allow USB debugging?" question. Made on the unit, kept on the unit, never copied to a card's logs. */
#ifndef ADB_KEY_H
#define ADB_KEY_H
#include <stdint.h>
struct adb_key;
/* stop: may be NULL; when it becomes 1 the making of a key is given up */
struct adb_key *adb_key_load(const char *file,const volatile int *stop);  /* made there (mode 600) when missing */
/* for a process of its own, before any phone is there: 0 when the file holds a usable key at the end. Never leaves half a file. */
int adb_key_make(const char *file);
int adb_key_sign(void *key,const uint8_t token[20],uint8_t out[256]);
const char *adb_key_public(const struct adb_key *);
void adb_key_free(struct adb_key *);
#endif
