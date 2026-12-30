/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_MIC_H
#define MMI_MIC_H
/* The car's microphones, cleaned by the unit's own speech library, as 16-bit
 * mono at the rate asked for. */
struct mmi_mic;
struct mmi_mic *mmi_mic_open(unsigned rate);
/* Takes exactly n samples; 0 when fewer are waiting. */
int mmi_mic_take(struct mmi_mic *,short *out,unsigned n);
void mmi_mic_close(struct mmi_mic *);
/* Records the raw microphone channels and the cleaned sound to two files. */
int mmi_mic_check(const char *folder,unsigned seconds);
#endif
