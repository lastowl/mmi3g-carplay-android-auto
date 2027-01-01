/* SPDX-License-Identifier: GPL-3.0-or-later. An Android phone over the network instead of the cable: the same calls as aa_usb.h. */
#ifndef MMI_AA_NET_H
#define MMI_AA_NET_H
#include <stddef.h>
#include <stdint.h>
struct aa_net;
/* listen: the phone calls this address of ours (never all of them). call: we call the phone (its "head unit server"). NULL: not possible */
struct aa_net *aa_net_listen(const char *ip,unsigned port);
struct aa_net *aa_net_call(const char *ip,unsigned port);
/* only a caller with this address is let in (NULL: any) */
int aa_net_expect(struct aa_net *,const char *phone_ip);
int aa_net_connect(struct aa_net *,uint64_t now_ms);     /* 0 not yet, 1 open, -1 it will not work */
int aa_net_send(void *net,const uint8_t *,size_t);       /* 0: all of it went out */
/* 0 nothing, 1 something, 2 feed said stop (*answer), -1 the phone is gone */
int aa_net_read(struct aa_net *,int (*feed)(void *,const uint8_t *,size_t),void *,int *answer);
int aa_net_gone(struct aa_net *);
const char *aa_net_why(const struct aa_net *);
void aa_net_close(struct aa_net *);
#endif
