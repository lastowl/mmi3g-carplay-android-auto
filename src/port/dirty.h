/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_DIRTY_H
#define MMI_DIRTY_H
/* Which parts of an I420 picture differ from what a screen buffer
 * shows. Width must be divisible by 40 and height by 16. */
struct mmi_dirty_run {unsigned x,y,width,rows;};
/* Differences of at most this many levels in a sample are not drawn (0 to 8,
 * default 0): the phone's video keeps changing samples by a level or two on a
 * still picture. What the screen shows never differs by more than this. */
void mmi_dirty_tolerance(unsigned levels);
/* Next changed run of at most 64 rows at or below *at (a multiple of 16,
 * start with 0). Returns 0 when nothing more has changed. */
int mmi_dirty_next(const unsigned char *now,const unsigned char *old,unsigned w,unsigned h,unsigned *at,struct mmi_dirty_run *run);
/* Remember that the screen now shows this rectangle of the new picture. */
void mmi_dirty_keep(unsigned char *old,const unsigned char *now,unsigned w,unsigned h,const struct mmi_dirty_run *run);
/* 1 when a size x size block differs by more than the tolerance; as and bs: bytes from line to line */
int mmi_dirty_block(const unsigned char *a,unsigned as,const unsigned char *b,unsigned bs,unsigned size);
#endif
