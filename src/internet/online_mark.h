/* SPDX-License-Identifier: GPL-3.0-or-later
 * Tells the add-on in Audi's menus that the phone gives internet: a new number in a file every 4 s while it is so, and no file
 * otherwise. The menus stop believing it 15 s after the last new number, so a program that died leaves nothing behind.
 * The file's name is in MMI_ONLINE_FILE; without it nothing is done. One caller at a time. */
#ifndef ONLINE_MARK_H
#define ONLINE_MARK_H
#include <stdint.h>
void online_mark(int online,uint64_t now_ms);
#endif
