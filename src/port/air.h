/* SPDX-License-Identifier: GPL-3.0-only
 * The lowest layer for wireless CarPlay: whole Ethernet frames over the car's own Wi-Fi, through /dev/bpf.
 * The receiver keeps its own network code (lwIP, IPv6 link-local), as over the cable. The MMI's network system is IPv4
 * only (io-pkt-v4), so it neither answers nor minds IPv6 frames: nothing of Audi's network settings is changed.
 * Only IPv6 frames for us or for groups are taken; everything else never reaches this program. */
#ifndef MMI_AIR_H
#define MMI_AIR_H
#include <stddef.h>
struct mmi_air;
struct mmi_air_counts {unsigned long in,in_bytes,out,out_bytes,cut,damaged,full,other;};
/* one interface, e.g. uap0; mac receives its address; why says what failed */
struct mmi_air *mmi_air_open(const char *interface_name,unsigned char mac[6],const char **why);
/* who sorts out foreign frames: "system" or "own" */
const char *mmi_air_filter(const struct mmi_air *);
int mmi_air_fd(const struct mmi_air *);
/* 0 sent, 1 busy (try again), -1 broken */
int mmi_air_send(struct mmi_air *,const unsigned char *frame,size_t n);
/* hands over what has arrived, never waits; number of frames, -1 broken */
int mmi_air_read(struct mmi_air *,void (*frame)(void *,const unsigned char *,size_t),void *);
const struct mmi_air_counts *mmi_air_counts(const struct mmi_air *);
void mmi_air_close(struct mmi_air *);
/* for the tests: the records of one read */
int mmi_air_records(struct mmi_air_counts *,const unsigned char *,size_t,void (*)(void *,const unsigned char *,size_t),void *);
#endif
