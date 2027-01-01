/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INET_CC_H
#define INET_CC_H
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
#include <errno.h>
#include <string.h>
#include <strings.h>
#ifndef BYTE_ORDER
#define LITTLE_ENDIAN 1234
#define BYTE_ORDER LITTLE_ENDIAN
#endif
#define LWIP_DONT_PROVIDE_BYTEORDER_FUNCTIONS
/* instead of lwIP's def.c, whose names CarPlay's lwIP already has */
#define lwip_htons(x) ((uint16_t)__builtin_bswap16((uint16_t)(x)))
#define lwip_ntohs(x) lwip_htons(x)
#define lwip_htonl(x) __builtin_bswap32((uint32_t)(x))
#define lwip_ntohl(x) lwip_htonl(x)
#define lwip_strnicmp(a,b,n) strncasecmp(a,b,n)
#define lwip_stricmp(a,b) strcasecmp(a,b)
#define lwip_itoa(r,n,v) snprintf(r,n,"%d",v)
#define PACK_STRUCT_STRUCT __attribute__((packed))
#define LWIP_PLATFORM_DIAG(x) do { } while (0)
#ifdef INET_TEST
#define LWIP_PLATFORM_ASSERT(x) do { fprintf(stderr,"lwIP assertion: %s\n",x); abort(); } while (0)
#else
#define LWIP_NOASSERT 1                /* internet must never end CarPlay */
#define LWIP_PLATFORM_ASSERT(x) do { } while (0)
#endif
#define LWIP_NO_INTTYPES_H 1
#define U16_F "u"
#define S16_F "d"
#define X16_F "x"
#define U32_F "u"
#define S32_F "d"
#define X32_F "x"
#define SZT_F "u"
#endif
