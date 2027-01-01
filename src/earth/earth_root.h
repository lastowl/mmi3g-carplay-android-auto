/* SPDX-License-Identifier: GPL-3.0-or-later
 * Google Earth's settings file ("dbRoot", old form): 6 fixed bytes, the map version (2), a key (1016), then the packed
 * text. earth_root_names() takes Google's current file and points the map, search and sign-in servers at "host".
 * Everything else, the map version included, stays Google's. */
#ifndef EARTH_ROOT_H
#define EARTH_ROOT_H
#include <stddef.h>
#include <stdint.h>
/* 0 = done, *out is malloc'ed. -1 = not such a file, damaged, or the three names are not all there once. */
int earth_root_names(const uint8_t *in,size_t n,const char *host,uint8_t **out,size_t *out_n);
int earth_root_version(const uint8_t *in,size_t n); /* -1 = not such a file */
/* The file's packed part as text, malloc'ed. */
int earth_root_text(const uint8_t *in,size_t n,uint8_t **text,size_t *text_n);
#endif
