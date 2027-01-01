/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_STATUS_PAGE_H
#define MMI_STATUS_PAGE_H
#include "video_session.h"
/* A text page on our own layer while the phone is connecting: which step the
 * connection is at, and where it stopped if it fails. The video takes the
 * layer over with its first picture. */
/* before the first stage: the steps of an Android phone instead of an iPhone's */
void mmi_status_android(void);
void mmi_status_wireless(void);
void mmi_status_attach(struct mmi_video_output *out);
void mmi_status_stage(const char *stage);
void mmi_status_finish(int rc,const char *stage,int hurry);
/* a page of plain lines from a file, kept for some seconds (no phone needed) */
int mmi_status_notice(struct mmi_video_output *out,const char *file,unsigned seconds);
/* the same letters and boxes for our other pages; size 0 small, 1 normal; boxes with even x and width */
/* in place of the phone's picture until mmi_page_end; finish: also give the screen back (no phone) */
int mmi_page_show(unsigned char *i420);
void mmi_page_end(void);
void mmi_page_finish(void);
void mmi_page_begin(unsigned char *i420,const char *title);
void mmi_page_text(unsigned char *i420,int x,int y,int size,const char *,int level);
int mmi_page_width(int size,const char *);
void mmi_page_box(unsigned char *i420,int x,int y,int w,int h,int luma,int u,int v);
/* for tests: draw into a caller's 800x480 I420 buffer */
void mmi_status_render(unsigned char *i420,int step,int failed,const char *stage,unsigned seconds,const char *file,int notice,int rc);
#endif
