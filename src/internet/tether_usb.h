/* SPDX-License-Identifier: GPL-3.0-or-later
 * The iPhone's "Apple USB Ethernet" interface (class ff/fd/01), which carries Personal Hotspot over the cable.
 * Pure parsing: no USB calls, no memory of its own. Written from the public description of the protocol. */
#ifndef TETHER_USB_H
#define TETHER_USB_H
#include <stddef.h>
#include <stdint.h>
struct tether_if {unsigned configuration,number,alternate,in,out,in_packet,out_packet;};
/* control requests on endpoint 0; wIndex is always the interface number */
#define TETHER_GET_MAC 0x00      /* type c0, 6 bytes back */
#define TETHER_CARRIER 0x45      /* type c0, 1 or more bytes back: tether_carrier() */
/* 04 (type 41) would ask for several packets per transfer. We do not send it, but a Mac or PC may have left the phone so. */
/* p: one whole configuration descriptor. 0 = found: it has this interface next to a CDC NCM pair (CarPlay's link). -1 = not there or damaged */
int tether_find(const uint8_t *p,size_t n,struct tether_if *out);
int tether_carrier(const uint8_t *p,size_t n); /* 1 = hotspot is on for this cable */
/* one bulk IN transfer, plain or packed. Calls frame() for each Ethernet frame. Returns how many, -1 = damaged */
int tether_receive(const uint8_t *p,size_t n,int (*frame)(void *,const uint8_t *,size_t),void *ctx);
#endif
