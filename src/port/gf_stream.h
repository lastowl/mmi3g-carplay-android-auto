/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_GF_STREAM_H
#define MMI_GF_STREAM_H
#include "video_session.h"
int mmi_panel_owned(void);
/* The MMI's own screen in front while the session goes on, and back again.
   show: 0 done, 1 not now (something else is on screen), -1 failed. */
int mmi_gf_stream_hide(void);
int mmi_gf_stream_show(void);
int mmi_gf_guard_worker(int continuous);
int mmi_gf_prepare_guard(const char *path,int continuous);
/* Open on the first decoded picture. A session retains the display until
 * teardown. The explicit short trial retains its original five-second limit. */
int mmi_gf_stream_output(long manager_pid,struct mmi_video_output *,int continuous);
int mmi_gf_stream_cleanup_result(void);
int mmi_gf_vcap_active(void);
/* pictures from the phone that were really put on the screen */
unsigned mmi_gf_stream_phone_shown(void);
/* one line about the last few seconds; a button or knob press was sent to the phone */
void mmi_gf_stream_watch(void);
void mmi_gf_stream_health(unsigned ms);
void mmi_gf_stream_pressed(void);
/* shows this volume over the phone's picture for 0.7 s, so say it again while it should stay; from any thread */
void mmi_gf_stream_volume(int level);
/* test card only: the phone's last picture as "W H\n" and I420 */
int mmi_gf_stream_shot(const char *path);
int mmi_gf_stream_expired(void);
#endif
