/* SPDX-License-Identifier: GPL-3.0-only. Bounded libavc software decoder. */
#ifndef CP_H264_H
#define CP_H264_H
#include "cp_screen.h"
struct cp_h264;
struct AVBufferRef;
/* The callback borrows I420 until it returns. To keep a decoder picture,
 * hold a separate reference to buffer, or make a copy when it is NULL.
 * width/height are coded dimensions, crop fields specify visible pixels. */
struct cp_h264_picture { const unsigned char *i420;unsigned width,height,left,top,visible_width,visible_height,error_macroblocks;
 int phone; /* 1: from the phone, 0: one of our own pages */
 const struct AVBufferRef *buffer; /* optional, read-only contiguous I420 */
 int full_range;                   /* pixels use 0 to 255 instead of 16 to 235 */
 /* stride 0: Y, U and V follow each other without gaps from i420 on. Otherwise i420 is Y only, u and v the others, with these line lengths */
 unsigned stride,cstride;const unsigned char *u,*v;
 /* optional: four numbers per 16x16 block (Y, U, V, unused). The same number as before in the same place = the same pixels, for pictures of one serial */
 const unsigned *ids;unsigned serial;
 unsigned ids_width;               /* blocks per row of ids; 0: width/16. More when this is a part of a larger decoded picture (Android Auto) */ };
/* Y, U and V without gaps, for readers that need that */
void cp_h264_flatten(const struct cp_h264_picture *,unsigned char *);
typedef int (*cp_h264_output)(void *,const struct cp_h264_picture *);
/* One software decoder per process, 6.75 MiB (720) or 8.25 MiB (800) decoder heap plus borrowed output.
 * 800x480 or 720x432 progressive, Baseline/High 3.0 and 3.1. No graphics/audio ownership or hardware decoder APIs. */
struct cp_h264 *cp_h264_create(cp_h264_output,void *);
int cp_h264_feed(struct cp_h264 *,const unsigned char *annexb,size_t);
int cp_h264_flush(struct cp_h264 *);
void cp_h264_destroy(struct cp_h264 *);
int cp_h264_screen_decoder(struct cp_h264 *,struct cp_screen_decoder *);
int cp_h264_workspace(struct cp_h264 *,unsigned char *,size_t);
int rx15_decode_check(void);
/* how much later than the quickest picture pictures now arrive here: grows when we fall behind the phone */
unsigned cp_h264_lag_ms(void);
#endif
