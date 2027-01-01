/* SPDX-License-Identifier: GPL-3.0-or-later. Desk only: asks our own proxy for one public map picture again and again. fetch_try PORT TIMES */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
static void ask(unsigned port,const char *path,int k){
 struct sockaddr_in a;char b[2048],head[64]="";int s=socket(AF_INET,SOCK_STREAM,0),n;long all=0;struct timeval w={20,0};time_t t=time(NULL);
 memset(&a,0,sizeof a);a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);a.sin_addr.s_addr=htonl(0x7f000001);
 setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&w,sizeof w);
 if(connect(s,(struct sockaddr *)&a,sizeof a)){printf("try=%d connect=no\n",k);close(s);return;}
 n=snprintf(b,sizeof b,"GET %s HTTP/1.1\r\nHost: kh.google.com\r\nConnection: close\r\n\r\n",path);send(s,b,(size_t)n,0);
 while((n=recv(s,b,sizeof b-1,0))>0){if(!all){b[n]=0;sscanf(b,"%63[^\r\n]",head);}all+=n;}
 printf("try=%d path=%.12s answer=\"%s\" bytes=%ld seconds=%ld end=%d\n",k,path,head,all,(long)(time(NULL)-t),n);close(s);
}
int main(int c,char **v){int k,m=c>2?atoi(v[2]):1;setvbuf(stdout,NULL,_IONBF,0);for(k=1;k<=m;k++){ask((unsigned)atoi(v[1]),k==3?"/dbRoot.v5":"/flatfile?f1-0-i.1030",k);sleep(3);}return 0;}
