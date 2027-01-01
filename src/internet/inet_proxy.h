/* SPDX-License-Identifier: GPL-3.0-or-later
 * A small HTTP proxy for the MMI's own programs. It listens on 127.0.0.1 only, reaches only the servers on its list,
 * and gets its connections from "ops": lwIP over the iPhone's cable, a relay over adb, or plain sockets at the desk.
 * One thread, nothing waits: call proxy_step() from the owner's loop. Memory is fixed when it opens. */
#ifndef INET_PROXY_H
#define INET_PROXY_H
#include <stddef.h>
#include <stdint.h>
#define PROXY_CONNECTIONS 6
struct proxy_ops {
 void *ctx;
 int (*dial)(void *,int id,const char *host,unsigned port);   /* 0 = started, -1 = no */
 int (*state)(void *,int id);                                  /* 0 = still connecting, 1 = open, -1 = failed */
 int (*send)(void *,int id,const uint8_t *,size_t);            /* bytes taken, 0 = not now, -1 = broken */
 int (*recv)(void *,int id,uint8_t *,size_t);                  /* bytes, 0 = none now, -1 = ended */
 void (*close)(void *,int id);                                 /* always called once after a dial that returned 0 */
};
struct proxy_limits {
 const char *const *hosts; /* ends with NULL. "kh.google.com" exact, ".google.com" any name below it */
 uint32_t rate;            /* bytes a second, both ways together. 0 = no limit */
 uint64_t budget;          /* bytes for this proxy's life. 0 = no limit */
};
struct proxy_numbers {uint64_t bytes;unsigned opened,refused,failed,open_now;};
struct proxy;
struct proxy *proxy_open(unsigned port,const struct proxy_ops *,const struct proxy_limits *); /* port 0 = any */
unsigned proxy_port(const struct proxy *);
void proxy_link(struct proxy *,int up);  /* the phone's internet came or went. Starts as down; down closes everything */
void proxy_hold(struct proxy *,int on);  /* CarPlay needs the time: move nothing, keep the connections */
int proxy_step(struct proxy *,uint64_t now_ms); /* 1 = something moved, 0 = idle */
void proxy_count(const struct proxy *,struct proxy_numbers *);
void proxy_close(struct proxy *);
/* for tests: 0 = allowed name */
int proxy_host_allowed(const char *const *hosts,const char *host);
#endif
