/* SPDX-License-Identifier: GPL-3.0-only
 * Wireless sound is compressed: AAC-LC for music, Opus for speech both ways. Everything here is whole-number maths. */
#ifndef MMI_SOUND_CODEC_H
#define MMI_SOUND_CODEC_H
#include <stddef.h>
struct mmi_snd;
enum { MMI_SND_AAC=1, MMI_SND_OPUS=2 };
#define MMI_SND_FRAMES 5760          /* the longest Opus piece at 48 kHz: 120 ms */
struct mmi_snd *mmi_snd_open(int kind,unsigned rate);
/* one packet in, 16-bit stereo out; frames made, 0 for none yet, -1 for a bad packet */
int mmi_snd_decode(struct mmi_snd *,const unsigned char *,size_t,short *out);
void mmi_snd_close(struct mmi_snd *);
/* Speech to the phone: 320 samples at 16 kHz (20 ms) make one Opus packet. */
#define MMI_VOICE_RATE 16000
#define MMI_VOICE_IN 320
#define MMI_VOICE_TICKS 960          /* what 20 ms is on Opus' 48 kHz clock */
struct mmi_voice;
struct mmi_voice *mmi_voice_open(void);
int mmi_voice_pack(struct mmi_voice *,const short *,unsigned char *out,int room);
void mmi_voice_close(struct mmi_voice *);
#endif
