/* SPDX-License-Identifier: GPL-3.0-or-later. Three streams from the phone become the one 48 kHz stereo stream the MMI plays. No threads. */
#ifndef MMI_AA_SOUND_H
#define MMI_AA_SOUND_H
#include <stddef.h>
#include <stdint.h>
#define AA_RING 65536 /* frames of 48 kHz stereo each: 1.3 s */
struct aa_sound {struct {int16_t f[AA_RING][2];unsigned head,count;int on;} s[3];unsigned dropped;};
/* which: 0 music (48 kHz stereo), 1 speech, 2 system (16 kHz mono) */
void aa_sound_put(struct aa_sound *,int which,const uint8_t *,size_t);
void aa_sound_state(struct aa_sound *,int which,int on);
/* n frames into out: 1 when there was something to play; a stream that runs gives only whole pieces, one that ended gives its rest */
int aa_sound_take(struct aa_sound *,int16_t *out,unsigned n);
unsigned aa_sound_waiting(const struct aa_sound *); /* frames, of the fullest stream */
/* keep only the newest `keep` frames of every stream: after a pause of the output, what waited would stay a delay */
void aa_sound_trim(struct aa_sound *,unsigned keep);
void aa_sound_clear(struct aa_sound *);
#endif
