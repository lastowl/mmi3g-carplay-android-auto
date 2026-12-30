/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_MUSIC_H
#define MMI_MUSIC_H
#include "cp_airplay.h"
#include "lwip/netif.h"
struct mmi_music;
struct mmi_music *mmi_music_create(struct netif *,const ip6_addr_t *);
int mmi_music_formats(struct cp_plist *);
int mmi_music_setup(struct mmi_music *,struct cp_airplay *,const struct cp_plist *,
                    int stream,struct cp_plist *reply,int array);
void mmi_music_stop(struct mmi_music *);
void mmi_music_stop_type(struct mmi_music *,unsigned type);
void mmi_music_step(struct mmi_music *,uint64_t now);
void mmi_music_destroy(struct mmi_music *);
/* 1: the driver chose RADIO or MEDIA, the output is Audi's; 0: ours again */
void mmi_music_away(int on);
int mmi_music_playing(uint64_t now);
int mmi_speaker_check(void);
int mmi_music_check(void);
#endif
