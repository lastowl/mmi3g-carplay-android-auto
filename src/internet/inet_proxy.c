/* SPDX-License-Identifier: GPL-3.0-or-later. See inet_proxy.h */
#include "inet_proxy.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#define HEAD 4096   /* longest request head */
#define DOWN 8192
#define HOST 128
#define T_HEAD 10000u
#define T_DIAL 20000u
#define T_IDLE 60000u
#define T_LAST 5000u
enum {FREE,HEADING,DIALING,RELAY,LAST}; /* LAST: only the rest for the client is left */
struct conn {
 int stage,fd,dialed,tunnel,over;uint64_t at;
 uint8_t up[HEAD+HOST+64],down[DOWN];size_t up_n,up_at,down_n,down_at;
};
struct proxy {
 int fd,up,hold;unsigned port,turn;struct proxy_ops ops;struct proxy_limits lim;struct proxy_numbers num;
 uint64_t last;uint32_t tokens;struct conn c[PROXY_CONNECTIONS];
};
static int nonblock(int fd){int f=fcntl(fd,F_GETFL,0);return f<0?-1:fcntl(fd,F_SETFL,f|O_NONBLOCK);}
static int later(void){return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR;}
static int low(int c){return c>='A'&&c<='Z'?c+32:c;}
static int same(const char *a,const char *b,size_t n){size_t i;for(i=0;i<n;i++)if(!a[i]||low((unsigned char)a[i])!=low((unsigned char)b[i]))return 0;return 1;}
/* letters, digits, dot and minus only: the name may end up in a command line on the phone */
static int plain_host(const char *h){
 size_t i,n=strlen(h);if(!n||n>=HOST||h[0]=='.'||h[0]=='-')return 0;
 for(i=0;i<n;i++){int c=low((unsigned char)h[i]);if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='-'))return 0;}
 return 1;
}
int proxy_host_allowed(const char *const *l,const char *h){
 size_t n;if(!l||!h||!plain_host(h))return -1;
 for(n=strlen(h);*l;l++){size_t k=strlen(*l);
  if(**l=='.'?n>k&&same(h+n-k,*l,k):n==k&&same(h,*l,k))return 0;}
 return -1;
}
struct proxy *proxy_open(unsigned port,const struct proxy_ops *ops,const struct proxy_limits *lim){
 struct proxy *p;struct sockaddr_in a;socklen_t n=sizeof a;int one=1,i;
 if(!ops||!ops->dial||!ops->state||!ops->send||!ops->recv||!ops->close||!lim||!lim->hosts||port>65535)return NULL;
 p=calloc(1,sizeof *p);if(!p)return NULL;
 p->ops=*ops;p->lim=*lim;for(i=0;i<PROXY_CONNECTIONS;i++)p->c[i].fd=-1;
 signal(SIGPIPE,SIG_IGN);
 memset(&a,0,sizeof a);a.sin_family=AF_INET;a.sin_port=htons((uint16_t)port);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 p->fd=socket(AF_INET,SOCK_STREAM,0);
 if(p->fd<0||setsockopt(p->fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one)||bind(p->fd,(struct sockaddr *)&a,sizeof a)||
    listen(p->fd,16)||nonblock(p->fd)||getsockname(p->fd,(struct sockaddr *)&a,&n)){if(p->fd>=0)close(p->fd);free(p);return NULL;}
 p->port=ntohs(a.sin_port);return p;
}
unsigned proxy_port(const struct proxy *p){return p?p->port:0;}
static void hang_up(struct proxy *p,int i){struct conn *c=&p->c[i];if(c->dialed){c->dialed=0;p->ops.close(p->ops.ctx,i);}}
static void drop(struct proxy *p,int i){struct conn *c=&p->c[i];hang_up(p,i);if(c->fd>=0)close(c->fd);c->fd=-1;c->stage=FREE;}
/* a short answer of our own, then the end */
static void say(struct proxy *p,int i,const char *status,uint64_t now){
 struct conn *c=&p->c[i];hang_up(p,i);
 c->down_at=0;c->down_n=(size_t)snprintf((char *)c->down,sizeof c->down,"HTTP/1.1 %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",status);
 c->stage=LAST;c->at=now;
}
static int spent(const struct proxy *p){return p->lim.budget&&p->num.bytes>=p->lim.budget;}
/* where the head ends (after the empty line), 0 = not yet */
static size_t head_end(const uint8_t *b,size_t n){size_t i;for(i=3;i<n;i++)if(b[i]=='\n'&&b[i-1]=='\r'&&b[i-2]=='\n'&&b[i-3]=='\r')return i+1;return 0;}
static int split_port(char *h,unsigned *port){
 char *c=strchr(h,':');unsigned long v=0;if(!c)return 0;
 *c++=0;if(!*c||strlen(c)>5)return -1;
 for(;*c;c++){if(*c<'0'||*c>'9')return -1;v=v*10+(unsigned)(*c-'0');}
 if(!v||v>65535)return -1;
 *port=(unsigned)v;return 0;
}
static int copy_host(char *to,const char *from,size_t n){if(!n||n>=HOST||memchr(from,0,n))return -1;memcpy(to,from,n);to[n]=0;return 0;}
/* Reads the head in c->up and starts the connection. NULL = started, else the status to answer with */
static const char *begin(struct proxy *p,int i,size_t end){
 static const char *const gone[]={"proxy-connection:","proxy-authorization:","connection:","keep-alive:",NULL};
 struct conn *c=&p->c[i];char *b=(char *)c->up,*line_end,*target,*version,*l;char host[HOST]="",named[HOST]="";
 unsigned port=80,tunnel,k;size_t out=0,rest=c->up_n-end,path_n;const char *path;uint8_t *n;
 if(memchr(b,0,end))return "400 Bad Request";
 line_end=memchr(b,'\r',end);if(!line_end||line_end[1]!='\n')return "400 Bad Request";
 target=memchr(b,' ',(size_t)(line_end-b));if(!target||target==b)return "400 Bad Request";
 target++;version=memchr(target,' ',(size_t)(line_end-target));
 if(!version||version==target||line_end-version!=9||memcmp(version," HTTP/1.",8))return "400 Bad Request";
 tunnel=target-b==8&&!memcmp(b,"CONNECT ",8);path=target;path_n=(size_t)(version-target);
 for(l=line_end+2;l<b+end-2;){ /* the Host line, for a program that does not know it talks to a proxy */
  char *e=memchr(l,'\r',(size_t)(b+end-l));if(!e||e[1]!='\n')return "400 Bad Request";
  if(e-l>5&&same(l,"host:",5)){char *v=l+5;while(v<e&&(*v==' '||*v=='\t'))v++;while(e>v&&(e[-1]==' '||e[-1]=='\t'))e--;
   if(*named||copy_host(named,v,(size_t)(e-v)))return "400 Bad Request";
   e=memchr(e,'\r',(size_t)(b+end-e));}
  l=e+2;
 }
 if(tunnel){port=0;if(copy_host(host,target,path_n))return "400 Bad Request";}
 else if(path_n>7&&same(target,"http://",7)){
  size_t h=7;while(h<path_n&&target[h]!='/'&&target[h]!='?')h++;
  if(copy_host(host,target+7,h-7))return "400 Bad Request";
  path=target+h;path_n-=h;
 }else if(*target=='/')memcpy(host,named,sizeof host);
 else return "400 Bad Request";
 if(split_port(host,&port)||!*host)return "400 Bad Request";
 if(port!=(tunnel?443u:80u)||proxy_host_allowed(p->lim.hosts,host)){p->num.refused++;return "403 Forbidden";}
 if(!p->up)return "503 Service Unavailable";
 if(spent(p)){p->num.refused++;return "503 Service Unavailable";}
 if(!tunnel){ /* build the head again: path only, our own Connection line, Host from the address */
  n=malloc(sizeof c->up);if(!n)return "503 Service Unavailable";
#define ADD(s,z) do{size_t z_=(z);if(z_>sizeof c->up-out){free(n);return "431 Request Header Fields Too Large";}memcpy(n+out,s,z_);out+=z_;}while(0)
  ADD(b,(size_t)(target-b));
  if(!path_n||*path!='/')ADD("/",1);
  ADD(path,path_n);ADD(version,(size_t)(line_end-version));ADD("\r\nHost: ",8);ADD(host,strlen(host));ADD("\r\nConnection: close\r\n",21);
  for(l=line_end+2;l<b+end-2;){char *e=(char *)memchr(l,'\n',(size_t)(b+end-l))+1;int skip=same(l,"host:",5);
   for(k=0;gone[k]&&!skip;k++)skip=(size_t)(e-l)>=strlen(gone[k])&&same(l,gone[k],strlen(gone[k]));
   if(!skip)ADD(l,(size_t)(e-l));
   l=e;}
  ADD("\r\n",2);ADD(b+end,rest);
#undef ADD
  memcpy(c->up,n,out);free(n);c->up_n=out;
 }else{memmove(c->up,c->up+end,rest);c->up_n=rest;}
 c->up_at=0;c->tunnel=(int)tunnel;
 if(p->ops.dial(p->ops.ctx,i,host,port)){p->num.failed++;return "502 Bad Gateway";}
 c->dialed=1;p->num.opened++;return NULL;
}
static size_t allowed(const struct proxy *p,size_t n){
 if(p->lim.rate&&n>p->tokens)n=p->tokens;
 if(p->lim.budget){uint64_t left=spent(p)?0:p->lim.budget-p->num.bytes;if(n>left)n=(size_t)left;}
 return n;
}
static void used(struct proxy *p,size_t n){p->num.bytes+=n;if(p->lim.rate)p->tokens-=(uint32_t)n;}
/* what waits for the client. 1 = moved, 0 = no, -1 = the client is gone */
static int to_client(struct conn *c){
 ssize_t k;if(c->down_at==c->down_n)return 0;
 k=send(c->fd,(const char *)c->down+c->down_at,c->down_n-c->down_at,0);
 if(k<0)return later()?0:-1;
 c->down_at+=(size_t)k;return k>0;
}
static int step_one(struct proxy *p,int i,uint64_t now){
 struct conn *c=&p->c[i];int moved=0,k;ssize_t r;size_t room;const char *no;
 if(c->stage==HEADING){
  r=recv(c->fd,(char *)c->up+c->up_n,HEAD-c->up_n,0);
  if(!r||(r<0&&!later())){drop(p,i);return 1;}
  if(r>0){size_t end;c->up_n+=(size_t)r;moved=1;end=head_end(c->up,c->up_n);
   if(end){no=begin(p,i,end);if(no)say(p,i,no,now);else{c->stage=DIALING;c->at=now;}return 1;}
   if(c->up_n==HEAD){say(p,i,"431 Request Header Fields Too Large",now);return 1;}}
  if(now-c->at>T_HEAD){drop(p,i);return 1;}
  return moved;
 }
 if(c->stage==DIALING){
  k=p->ops.state(p->ops.ctx,i);
  if(k<0||(!k&&now-c->at>T_DIAL)){p->num.failed++;say(p,i,k<0?"502 Bad Gateway":"504 Gateway Timeout",now);return 1;}
  if(!k)return 0;
  c->stage=RELAY;c->at=now;c->over=0;
  if(c->tunnel){static const char ok[]="HTTP/1.1 200 Connection established\r\n\r\n";memcpy(c->down,ok,sizeof ok-1);c->down_n=sizeof ok-1;}
  return 1;
 }
 if((k=to_client(c))<0){drop(p,i);return 1;}
 if(k){moved=1;c->at=now;}
 if(c->stage==LAST||c->over){
  if(c->down_at==c->down_n||now-c->at>T_LAST){
   if(c->down_at==c->down_n)shutdown(c->fd,SHUT_WR); /* the client sees the end, not a reset */
   {char waste[512];while(recv(c->fd,waste,sizeof waste,0)>0);}
   drop(p,i);return 1;}
  return moved;
 }
 if(spent(p)){c->over=1;hang_up(p,i);return 1;}
 /* client to phone */
 if(c->up_at==c->up_n){c->up_at=c->up_n=0;r=recv(c->fd,(char *)c->up,sizeof c->up,0);
  if(!r||(r<0&&!later())){drop(p,i);return 1;}
  if(r>0){c->up_n=(size_t)r;moved=1;}}
 if(c->up_at<c->up_n&&(room=allowed(p,c->up_n-c->up_at))){
  k=p->ops.send(p->ops.ctx,i,c->up+c->up_at,room);
  if(k<0||(size_t)k>room){c->over=1;hang_up(p,i);return 1;}
  if(k){c->up_at+=(size_t)k;used(p,(size_t)k);moved=1;c->at=now;}
 }
 /* phone to client */
 if(c->down_at==c->down_n){c->down_at=c->down_n=0;
  if((room=allowed(p,sizeof c->down))){
   k=p->ops.recv(p->ops.ctx,i,c->down,room);
   if(k<0||(size_t)k>room){c->over=1;hang_up(p,i);return 1;}
   if(k){c->down_n=(size_t)k;used(p,(size_t)k);moved=1;c->at=now;if(to_client(c)<0){drop(p,i);return 1;}}
  }}
 if(now-c->at>T_IDLE){drop(p,i);return 1;}
 return moved;
}
int proxy_step(struct proxy *p,uint64_t now){
 int i,moved=0;uint64_t gone;if(!p)return 0;
 if(now<p->last||!p->last)p->last=now;
 gone=now-p->last;
 if(p->lim.rate){uint64_t add=(gone>1000?1000:gone)*p->lim.rate/1000,most=p->lim.rate/4+1; /* a quarter of a second in one go */
  if(add||gone>1000){p->last=now;p->tokens=(uint32_t)(p->tokens+add>most?most:p->tokens+add);}
 }else p->last=now;
 if(p->hold){for(i=0;i<PROXY_CONNECTIONS;i++)if(p->c[i].stage!=FREE)p->c[i].at=now;return 0;}
 for(i=0;i<PROXY_CONNECTIONS;i++)if(p->c[i].stage==FREE){
  struct conn *c=&p->c[i];int fd=accept(p->fd,NULL,NULL);if(fd<0)break;
  if(nonblock(fd)){close(fd);continue;}
  c->fd=fd;c->stage=HEADING;c->at=now;c->dialed=c->tunnel=c->over=0;c->up_n=c->up_at=c->down_n=c->down_at=0;moved=1;
 }
 /* another one first each time, so that one download does not take the whole rate */
 for(i=0;i<PROXY_CONNECTIONS;i++){int k=(int)((p->turn+(unsigned)i)%PROXY_CONNECTIONS);if(p->c[k].stage!=FREE)moved|=step_one(p,k,now);}
 p->turn=(p->turn+1)%PROXY_CONNECTIONS;return moved;
}
void proxy_hold(struct proxy *p,int on){if(p)p->hold=on;}
void proxy_link(struct proxy *p,int up){int i;if(!p)return;p->up=up;if(!up)for(i=0;i<PROXY_CONNECTIONS;i++)if(p->c[i].stage!=FREE)drop(p,i);}
void proxy_count(const struct proxy *p,struct proxy_numbers *n){int i;if(!p||!n)return;*n=p->num;n->open_now=0;for(i=0;i<PROXY_CONNECTIONS;i++)n->open_now+=p->c[i].stage!=FREE;}
void proxy_close(struct proxy *p){if(!p)return;proxy_link(p,0);close(p->fd);free(p);}
