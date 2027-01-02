/* SPDX-License-Identifier: GPL-3.0-only. See update_fetch.h */
#include "update_fetch.h"
#include "update_check.h"
#include "aa/aa_tls.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#ifdef __QNXNTO__
#include <dlfcn.h>
#ifndef SSL_ERROR_ZERO_RETURN
#define SSL_ERROR_ZERO_RETURN 6
#endif
static long (*ssl_ctrl)(SSL *,int,long,void *);
static int tls_ready(void){void *l,*s;const char *f=getenv("MMI_TLS_LIBRARY");if(aa_tls_load()||!(l=dlopen(f,RTLD_NOW|RTLD_LOCAL))||!(s=dlsym(l,"SSL_ctrl")))return -1;memcpy(&ssl_ctrl,&s,sizeof s);return 0;}
#else
#define ssl_ctrl SSL_ctrl
static int tls_ready(void){return 0;}
#endif
struct wire {int fd;SSL_CTX *ctx;SSL *ssl;BIO *in,*out;};
static int all(int fd,const char *b,size_t n){while(n){ssize_t k=send(fd,b,n,0);if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static int flush(struct wire *w){char b[4096];int n;while((n=BIO_read(w->out,b,sizeof b))>0)if(all(w->fd,b,(size_t)n))return -1;return 0;}
/* what the server sent, into OpenSSL. 1 = some, 0 = ended, -1 = broken or nothing for a minute */
static int feed(struct wire *w){char b[4096];ssize_t n=recv(w->fd,b,sizeof b,0);if(n<=0)return n?-1:0;return BIO_write(w->in,b,(int)n)==(int)n?1:-1;}
static void hang_up(struct wire *w){if(w->ssl)SSL_free(w->ssl);if(w->ctx)SSL_CTX_free(w->ctx);if(w->fd>=0)close(w->fd);memset(w,0,sizeof *w);w->fd=-1;}
static int call(struct wire *w,unsigned port,const char *host){
 struct sockaddr_in a;struct timeval t={60,0};char b[600];size_t n=0;int r;
 memset(w,0,sizeof *w);memset(&a,0,sizeof a);a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);a.sin_addr.s_addr=htonl(0x7f000001);
 if((w->fd=socket(AF_INET,SOCK_STREAM,0))<0)return -1;
 setsockopt(w->fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);setsockopt(w->fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
 if(connect(w->fd,(struct sockaddr *)&a,sizeof a))return -1;
 r=snprintf(b,sizeof b,"CONNECT %s:443 HTTP/1.1\r\nHost: %s:443\r\n\r\n",host,host);if(r<0||(size_t)r>=sizeof b||all(w->fd,b,(size_t)r))return -1;
 /* a byte at a time: what follows the head belongs to the server */
 while(n<sizeof b-1&&recv(w->fd,b+n,1,0)==1){n++;if(n>3&&!memcmp(b+n-4,"\r\n\r\n",4))break;}
 b[n]=0;if(strncmp(b,"HTTP/1.",7)||strncmp(b+8," 200",4)){printf("update_proxy=%.24s\n",n?b:"silent");return -1;}
 if(!(w->ctx=SSL_CTX_new(TLS_client_method()))||!(w->ssl=SSL_new(w->ctx)))return -1;
 w->in=BIO_new(BIO_s_mem());w->out=BIO_new(BIO_s_mem());if(!w->in||!w->out)return -1;
 SSL_set_bio(w->ssl,w->in,w->out);SSL_set_connect_state(w->ssl);
 if(ssl_ctrl(w->ssl,55 /* the server's name */,0,(void *)host)!=1)return -1;
 for(;;){r=SSL_do_handshake(w->ssl);if(flush(w))return -1;if(r==1)return 0;if(SSL_get_error(w->ssl,r)!=SSL_ERROR_WANT_READ||feed(w)<=0){puts("update_tls=failed");return -1;}}
}
static int say_all(struct wire *w,const char *b){int n=(int)strlen(b);return SSL_write(w->ssl,b,n)==n?flush(w):-1;}
static int hear(struct wire *w,char *b,int most){int n,k;for(;;){n=SSL_read(w->ssl,b,most);if(flush(w))return -1;if(n>0)return n;k=SSL_get_error(w->ssl,n);if(k==SSL_ERROR_ZERO_RETURN)return 0;if(k!=SSL_ERROR_WANT_READ)return -1;if((k=feed(w))<=0)return k;}}
static const char *line(const char *head,const char *name){size_t n=strlen(name);const char *p=head;while((p=strstr(p,"\r\n"))){p+=2;if(!strncasecmp(p,name,n)&&p[n]==':'){p+=n+1;while(*p==' ')p++;return p;}}return NULL;}
/* bytes from..to (0 = to the end) behind the redirects, added to f. 0 all of it, 404 no such file, -1 cut or refused */
static int get(unsigned port,unsigned long from,unsigned long to,FILE *f){
 static char host[128],path[4096],b[16384];int hops,n,rc=-1;
 strcpy(host,UPDATE_HOST);strcpy(path,UPDATE_PATH);
 for(hops=0;hops<5;hops++){
  struct wire w;char last[24]="";char *end=NULL;int have=0,status;const char *l;unsigned long start,left;
  if(to)snprintf(last,sizeof last,"%lu",to);
  if(call(&w,port,host))goto out;
  n=snprintf(b,sizeof b,"GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: mmi-update\r\nAccept: */*\r\nRange: bytes=%lu-%s\r\nConnection: close\r\n\r\n",path,host,from,last);
  if(n<0||(size_t)n>=sizeof b||say_all(&w,b))goto out;
  while(have<(int)sizeof b-1&&(n=hear(&w,b+have,(int)sizeof b-1-have))>0){have+=n;b[have]=0;if((end=strstr(b,"\r\n\r\n")))break;}
  if(!end||sscanf(b,"HTTP/1.%*d %d",&status)!=1)goto out;
  end[2]=0;end+=4;
  if(status/100==3){
   size_t h,p;if(!(l=line(b,"location"))||strncasecmp(l,"https://",8))goto out;
   l+=8;h=strcspn(l,"/\r");p=strcspn(l+h,"\r");if(!h||h>=sizeof host||l[h]!='/'||p>=sizeof path)goto out;
   memcpy(host,l,h);host[h]=0;memcpy(path,l+h,p);path[p]=0;hang_up(&w);continue;}
  if(status==404){rc=404;goto out;}
  if(status!=206||!(l=line(b,"content-range"))||sscanf(l,"bytes %lu-",&start)!=1||start!=from||!(l=line(b,"content-length"))){printf("update_answer=%d\n",status);goto out;}
  left=strtoul(l,NULL,10);if(left>70ul*1024*1024)goto out;
  n=have-(int)(end-b);if((unsigned long)n>left)goto out;
  if(n&&fwrite(end,1,(size_t)n,f)!=(size_t)n)goto out;
  for(left-=(unsigned long)n;left;left-=(unsigned long)n){n=hear(&w,b,left<sizeof b?(int)left:(int)sizeof b);if(n<=0||fwrite(b,1,(size_t)n,f)!=(size_t)n)goto out;}
  rc=0;
out:
  if(fflush(f))rc=-1;
  hang_up(&w);return rc;}
 return -1;
}
static long size_of(const char *p){struct stat s;return stat(p,&s)?-1:(long)s.st_size;}
static int same_start(const char *a,const char *b,unsigned long n){
 FILE *x=fopen(a,"rb"),*y=fopen(b,"rb");int same=x&&y;while(same&&n--){int c=fgetc(x);same=c!=EOF&&c==fgetc(y);}
 if(x)fclose(x);if(y)fclose(y);return same;}
enum update_got update_fetch(unsigned port,const char *folder,const char *now,const unsigned char key[32]){
 char head[300],part[300],done[300],v[24],v2[24];const char *why="?";unsigned long list_end,whole;long have;FILE *f;int r;
 if(strlen(folder)>200||tls_ready())return UPDATE_BAD;
 snprintf(head,sizeof head,"%s/mmi3g-head.part",folder);snprintf(part,sizeof part,"%s/mmi3g-data.part",folder);snprintf(done,sizeof done,"%s/mmi3g-update.bin",folder);
 /* first only the signed list: a few kilobytes say whether there is anything to fetch */
 if(!(f=fopen(head,"wb")))return UPDATE_BAD;
 r=get(port,0,UPDATE_HEAD+UPDATE_LIST-1,f);fclose(f);
 if(r){unlink(head);printf("update_fetch=%s\n",r==404?"no_update_file_there":"no_answer");return r==404?UPDATE_NOTHING_NEWER:UPDATE_LATER;}
 if(update_start(head,key,v,&list_end,&whole,&why)){unlink(head);printf("update_fetch=refused why=%s\n",why);return UPDATE_BAD;}
 printf("update_there=%s bytes=%lu\n",v,whole);
 if(!update_newer(v,now)){unlink(head);unlink(part);unlink(done);return UPDATE_NOTHING_NEWER;}
 if(!update_info(done,key,v2,&why)&&!strcmp(v,v2)&&same_start(head,done,list_end)){unlink(head);puts("update_fetch=there_already");return UPDATE_FETCHED;}
 unlink(done);have=size_of(part);
 if(have<(long)list_end||(unsigned long)have>whole||!same_start(head,part,list_end)){unlink(part);if(rename(head,part))return UPDATE_BAD;have=size_of(part);}
 else unlink(head);
 if((unsigned long)have<whole){
  printf("update_fetch=from %ld of %lu\n",have,whole);fflush(stdout);
  if(!(f=fopen(part,"ab")))return UPDATE_BAD;
  r=get(port,(unsigned long)have,0,f);fclose(f);
  if(r){printf("update_fetch=cut at %ld\n",size_of(part));return UPDATE_LATER;}}
 if(update_whole(part,key,v2,&why)||strcmp(v,v2)){unlink(part);printf("update_fetch=refused why=%s\n",why);return UPDATE_BAD;}
 if(rename(part,done))return UPDATE_BAD;
 printf("update_fetch=done version=%s\n",v);return UPDATE_FETCHED;
}
