/* SPDX-License-Identifier: GPL-3.0-or-later
 * The phone's directions as a small file in memory for the menus' side. Off unless MMI_NAV=1.
 * One thread uses it. The log gets message numbers only, never a street. */
#ifndef NAVFILE_H
#define NAVFILE_H
#include "dashnav.h"
#define NAV_FILE "/dev/shmem/smartphone-nav" /* not .txt: the card's log copy must never take it, it says where the car is */
int navfile_on(void);
void navfile_start(void);                      /* a phone connected */
void navfile_message(int android, unsigned id, const uint8_t *body, size_t n);
void navfile_tick(void);                       /* often: writes a change, and every 1.5 s while a route runs */
void navfile_end(void);                        /* the phone is gone: no file */
#endif
