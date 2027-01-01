/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_PCM_OUTPUT_H
#define MMI_PCM_OUTPUT_H
#include <stddef.h>
struct pcm_output;
struct pcm_output *pcm_open_media(unsigned rate,unsigned *fragment);
int pcm_write_media(struct pcm_output *,const void *,size_t);
unsigned pcm_level_media(struct pcm_output *);
unsigned pcm_idle_air(struct pcm_output *);
int pcm_dead_media(struct pcm_output *);
void pcm_idle_media(struct pcm_output *);
void pcm_close_media(struct pcm_output *);
#endif
