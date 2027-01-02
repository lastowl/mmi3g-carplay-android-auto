/* SPDX-License-Identifier: GPL-3.0-or-later
 * What Google Earth in Audi's navigation asks for, between the proxy and the phone's internet: struct proxy_ops in, the
 * same out. Plain HTTP on port 80 only.
 *   GET /dbRoot.v5    Google's current settings file with our server name in it (later/earth/src/earth_root.c), from memory
 *   POST /geauth      our own short or long answer, or one from a file for tests at the desk
 *   GET /flatfile     only GEMMI index, image and terrain queries, including batches.
 *                     No client headers or extra query parameters are forwarded.
 *                     Redirects and invalid upstream status lines fail locally.
 *   anything else     404, and nothing leaves the unit */
#ifndef EARTH_ANSWERS_H
#define EARTH_ANSWERS_H
#include "inet_proxy.h"
struct earth_config {
 struct proxy_ops net;           /* the way out; its connection number "own" must be free for us */
 int own;
 const char *server;             /* "kh.google.com" */
 const char *name;               /* what the settings file names as server; the proxy must let it through */
 const char *auth1,*auth2;       /* files: the short sign-in answer and the long one. NULL = our own answer */
};
struct earth_numbers {unsigned roots,signins,passed,refused,failed;int version;};
struct earth;
struct earth *earth_open(const struct earth_config *);
void earth_ops(struct earth *,struct proxy_ops *);
void earth_step(struct earth *,uint64_t now_ms,int online); /* fetches the settings file when somebody waits for it */
void earth_count(const struct earth *,struct earth_numbers *);
void earth_close(struct earth *);
extern const char *const update_hosts[]; /* the only names that port 443 goes through for */
#endif
