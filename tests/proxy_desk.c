/* Desk only: the MMI's own proxy and map layer over this computer's sockets, as the phone's internet would be. proxy_desk PORT SECONDS */
#include "earth_answers.h"
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static int fd[16];
static int dial(void *c,int i,const char *h,unsigned port){struct addrinfo q,*a;char p[8];(void)c;printf("dial %s:%u\n",h,port);fflush(stdout);memset(&q,0,sizeof q);q.ai_family=AF_INET;q.ai_socktype=SOCK_STREAM;snprintf(p,8,"%u",port);if(getaddrinfo(h,p,&q,&a))return -1;fd[i]=socket(AF_INET,SOCK_STREAM,0);if(connect(fd[i],a->ai_addr,a->ai_addrlen)){freeaddrinfo(a);close(fd[i]);return -1;}freeaddrinfo(a);fcntl(fd[i],F_SETFL,O_NONBLOCK);return 0;}
static int state(void *c,int i){(void)c;(void)i;return 1;}
static int out(void *c,int i,const uint8_t *b,size_t n){ssize_t k=send(fd[i],b,n,0);(void)c;return k>=0?(int)k:errno==EAGAIN?0:-1;}
static int in(void *c,int i,uint8_t *b,size_t n){ssize_t k=recv(fd[i],b,n,0);(void)c;return k>0?(int)k:!k?-1:errno==EAGAIN?0:-1;}
static void end(void *c,int i){(void)c;close(fd[i]);}
static uint64_t ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;}
int main(int n,char **v){
 static const char *hosts[]={"kh.google.com","127.0.0.1","github.com","release-assets.githubusercontent.com","objects.githubusercontent.com",NULL};
 struct earth_config e;struct earth *m;struct proxy_ops o;struct proxy_limits l;struct proxy *p;struct timespec nap={0,2000000L};uint64_t stop;struct proxy_numbers k;
 if(n<3)return 64;
 signal(SIGPIPE,SIG_IGN);memset(&e,0,sizeof e);e.net.dial=dial;e.net.state=state;e.net.send=out;e.net.recv=in;e.net.close=end;e.own=PROXY_CONNECTIONS;e.server="kh.google.com";e.name="127.0.0.1";
 m=earth_open(&e);earth_ops(m,&o);memset(&l,0,sizeof l);l.hosts=hosts;l.rate=getenv("RATE")?(uint32_t)atoi(getenv("RATE")):100000;p=proxy_open((unsigned)atoi(v[1]),&o,&l);if(!p)return 1;
 proxy_link(p,1);for(stop=ms()+(uint64_t)atoi(v[2])*1000;ms()<stop;)if(!proxy_step(p,ms()))nanosleep(&nap,NULL);
 proxy_count(p,&k);printf("bytes=%lu opened=%u refused=%u failed=%u\n",(unsigned long)k.bytes,k.opened,k.refused,k.failed);proxy_close(p);earth_close(m);return 0;}
