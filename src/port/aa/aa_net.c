/* SPDX-License-Identifier: GPL-3.0-or-later. See aa_net.h. */
#include "aa_net.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#ifdef __QNXNTO__
#ifndef TCP_NODELAY
#define TCP_NODELAY 1
#endif
#else
#include <netinet/tcp.h>
#endif
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#ifdef MSG_NOSIGNAL
#define QUIET MSG_NOSIGNAL
#else
#define QUIET 0
#endif
struct aa_net {int door,s,calling,gone,strangers;struct sockaddr_in at;struct in_addr only;int one;uint64_t began,again;const char *why;uint8_t b[16384];};
static uint64_t ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;}
static int ready(int s){int one=1,room=65536;if(s>=FD_SETSIZE)return -1;
 setsockopt(s,SOL_SOCKET,SO_SNDBUF,&room,sizeof room); /* answers and voice wait here while the Wi-Fi pauses */
#ifdef SO_NOSIGPIPE
 setsockopt(s,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof one);
#endif
#if !defined MSG_NOSIGNAL && !defined SO_NOSIGPIPE
 signal(SIGPIPE,SIG_IGN); /* the MMI has neither: writing to a phone that hung up would end the whole program, with the screen still ours */
#endif
 setsockopt(s,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);return fcntl(s,F_SETFL,O_NONBLOCK)<0||fcntl(s,F_SETFD,FD_CLOEXEC)<0?-1:0;}
static struct aa_net *make(const char *ip,unsigned port){
 struct aa_net *n;struct in_addr a;if(!ip||!port||port>65535||inet_aton(ip,&a)!=1||a.s_addr==INADDR_ANY||!(n=calloc(1,sizeof *n)))return NULL;
 n->door=n->s=-1;n->at.sin_family=AF_INET;n->at.sin_port=htons((unsigned short)port);n->at.sin_addr=a;return n;}
struct aa_net *aa_net_listen(const char *ip,unsigned port){
 struct aa_net *n=make(ip,port);int one=1;if(!n)return NULL;
 if((n->door=socket(AF_INET,SOCK_STREAM,0))<0||setsockopt(n->door,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one)||bind(n->door,(void *)&n->at,sizeof n->at)||listen(n->door,2)||ready(n->door)){
  printf("android_net=cannot_listen errno=%d\n",errno);aa_net_close(n);return NULL;}
 return n;}
struct aa_net *aa_net_call(const char *ip,unsigned port){struct aa_net *n=make(ip,port);if(n)n->calling=1;return n;}
int aa_net_expect(struct aa_net *n,const char *ip){struct in_addr a;if(!ip){n->one=0;return 0;}if(inet_aton(ip,&a)!=1)return -1;n->only=a;n->one=1;return 0;}
int aa_net_connect(struct aa_net *n,uint64_t now){
 fd_set w;struct timeval none={0,0};int e=0;socklen_t z=sizeof e;
 if(n->s>=0&&!n->calling)return 1;
 if(n->calling==2)return 1;
 if(!n->calling){struct sockaddr_in who;socklen_t q=sizeof who;int s=accept(n->door,(void *)&who,&q);
  if(s<0){if(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR||errno==ECONNABORTED)return 0;n->why="accept";return -1;}
  if((n->one&&who.sin_addr.s_addr!=n->only.s_addr)||ready(s)){close(s);if(!n->strangers++)puts("android_net=stranger_refused");return 0;}
  n->s=s;close(n->door);n->door=-1; /* one phone: nobody else may knock now */
  puts("android_net=phone_called");return 1;}
 if(n->s<0){if(now<n->again)return 0;
  if((n->s=socket(AF_INET,SOCK_STREAM,0))<0||ready(n->s)){n->why="socket";return -1;}
  n->began=now;if(connect(n->s,(void *)&n->at,sizeof n->at)&&errno!=EINPROGRESS)goto later;}
 FD_ZERO(&w);FD_SET(n->s,&w);
 if(select(n->s+1,NULL,&w,NULL,&none)<1){if(now-n->began<5000)return 0;goto later;}
 if(getsockopt(n->s,SOL_SOCKET,SO_ERROR,&e,&z)||e)goto later;
 n->calling=2;puts("android_net=phone_answered");return 1;
later:
 close(n->s);n->s=-1;n->again=now+1000;return 0;}
int aa_net_send(void *v,const uint8_t *b,size_t k){
 struct aa_net *n=v;uint64_t end=ms()+8000; /* pauses of 4 s were seen on 2.4 GHz */
 while(k){ssize_t r;if(n->s<0||n->gone)return -1;
  r=send(n->s,b,k,QUIET);if(r>0){b+=r;k-=(size_t)r;continue;}
  if(r<0&&errno==EINTR)continue;
  if(r<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==ENOBUFS)){fd_set w;struct timeval t;uint64_t now=ms();
   if(now>=end){puts("android_net=send_stuck");n->gone=1;return -1;}
   t.tv_sec=0;t.tv_usec=20000;FD_ZERO(&w);FD_SET(n->s,&w);select(n->s+1,NULL,&w,NULL,&t);continue;}
  printf("android_net=send_failed errno=%d\n",errno);n->gone=1;return -1;}
 return 0;}
int aa_net_read(struct aa_net *n,int (*feed)(void *,const uint8_t *,size_t),void *c,int *answer){
 int i,any=0;if(n->s<0)return -1;
 for(i=0;i<8;i++){ssize_t r=recv(n->s,n->b,sizeof n->b,0);
  if(r>0){any=1;if((*answer=feed(c,n->b,(size_t)r)))return 2;continue;}
  if(r<0&&(errno==EINTR||errno==EAGAIN||errno==EWOULDBLOCK))break;
  if(!n->gone)printf("android_net=closed errno=%d\n",r?errno:0);
  n->gone=1;return -1;}
 return any?1:n->gone?-1:0;}
int aa_net_gone(struct aa_net *n){return n->gone;}
const char *aa_net_why(const struct aa_net *n){return n->why?n->why:"none";}
void aa_net_close(struct aa_net *n){if(!n)return;if(n->door>=0)close(n->door);if(n->s>=0)close(n->s);memset(n->b,0,sizeof n->b);free(n);}
