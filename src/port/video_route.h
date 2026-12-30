/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef R9_ROUTE_H
#define R9_ROUTE_H
#include "cp_screen.h"
#include <stdint.h>
struct route;
struct route *route_create(const struct cp_screen_decoder *,struct cp_screen_decoder *,void *,int (*)(void *));
void route_size(struct route *,unsigned,unsigned);
int route_silent(struct route *);
int route_enabled(struct route *);
int route_running(struct route *);
int route_poll(struct route *);
/* 1 when a full picture from the phone would help; at most once a second */
int route_wants_idr(uint64_t now);
void route_free(struct route *);
#endif
