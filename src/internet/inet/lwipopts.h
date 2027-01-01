/* SPDX-License-Identifier: GPL-3.0-or-later
 * The second lwIP: IPv4 to the phone's hotspot, client side only. Nothing of the unit is reachable: no ping answer, no
 * listeners, no forwarding, no fragments. All names get inet_ in front (rename.h), so CarPlay's IPv6 lwIP stays apart. */
#include "rename.h"
#define NO_SYS 1
#define SYS_LIGHTWEIGHT_PROT 0
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0
#define LWIP_IPV6 0
#define LWIP_IPV4 1
#define LWIP_ARP 1
#define LWIP_ETHERNET 1
#define LWIP_ICMP 0
#define LWIP_RAW 0
#define LWIP_IGMP 0
#define LWIP_AUTOIP 0
#define LWIP_STATS 0
#define IP_FORWARD 0
#define IP_REASSEMBLY 0
#define IP_FRAG 0
#define LWIP_UDP 1
#define LWIP_TCP 1
#define LWIP_DHCP 1
#define DHCP_DOES_ARP_CHECK 0          /* one cable, one phone */
#define LWIP_DHCP_BOOTP_FILE 0
#define LWIP_DNS 1
#define DNS_MAX_SERVERS 2
#define DNS_TABLE_SIZE 8               /* one for each connection */
#define DNS_MAX_NAME_LENGTH 128
#define LWIP_NETIF_HOSTNAME 0          /* the phone learns no name of ours */
#define ETH_PAD_SIZE 2                 /* the headers behind Ethernet's 14 bytes lie on 4 */
#ifdef __LP64__
#define MEM_ALIGNMENT 8                /* the Mac, for tests */
#else
#define MEM_ALIGNMENT 4
#endif
#define MEM_SIZE (96*1024)             /* received frames too: 7 connections with a full window fit */
#define PBUF_POOL_SIZE 4               /* only lwIP's own small needs; frames come from the heap */
#define PBUF_POOL_BUFSIZE 256
#define MEMP_NUM_PBUF 32
#define MEMP_NUM_UDP_PCB 12            /* DHCP and one port for each name question */
#define MEMP_NUM_TCP_PCB 14            /* 7 in use, 7 on their way out */
#define MEMP_NUM_TCP_PCB_LISTEN 1
#define MEMP_NUM_TCP_SEG 48
#define TCP_MSS 1460
#define TCP_WND (6*TCP_MSS)            /* 8760 bytes */
#define TCP_SND_BUF (3*TCP_MSS)
#define TCP_SND_QUEUELEN 12
#define LWIP_DISABLE_TCP_SANITY_CHECKS 1 /* frames do not come from the pool */
#define TCP_SYNMAXRTX 4
#define TCP_MAXRTX 8
#define TCP_LISTEN_BACKLOG 0
#define LWIP_TCP_KEEPALIVE 0
#define LWIP_CHECKSUM_CTRL_PER_NETIF 0
#ifdef __cplusplus
#error C only
#endif
#include <stdint.h>
uint32_t inet_random(void);
#define LWIP_RAND() inet_random()
#define LWIP_HOOK_TCP_ISN(a,b,c,d) inet_random()
#define LWIP_HOOK_FILENAME "lwipopts.h"
