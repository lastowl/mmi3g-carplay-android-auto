/* SPDX-License-Identifier: GPL-3.0-or-later
 * The three zlib calls earth_root.c needs, from the unit's own /usr/lib/libz.so.2 (1.2.3), found when first used. */
#ifndef UNIT_ZLIB_H
#define UNIT_ZLIB_H
typedef unsigned long uLong,uLongf;
#define Z_OK 0
#ifndef uncompress                     /* own names: a libz linked in later is not disturbed */
#define uncompress unit_uncompress
#define compress2 unit_compress2
#define compressBound unit_compressBound
#endif
int uncompress(unsigned char *to,uLongf *to_n,const unsigned char *from,uLong from_n);
int compress2(unsigned char *to,uLongf *to_n,const unsigned char *from,uLong from_n,int level);
uLong compressBound(uLong n);
#endif
