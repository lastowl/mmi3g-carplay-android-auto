/* SPDX-License-Identifier: GPL-3.0-or-later. aa_wifi against the reference's own bytes and random damage; aa_net against a pretend phone. */
#include "aa_net.h"
#include "aa_wifi.h"
#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
static int bad;
#define OK(cond_,label_) do{if(!(cond_)){bad++;printf("FAIL line %d %s\n",__LINE__,label_);}else printf("PASS %s\n",label_);}while(0)
static uint8_t got[4096];static size_t ngot;static int refuse;
static int w(void *c,const uint8_t *b,size_t n){(void)c;if(refuse)return -1;if(ngot+n<=sizeof got){memcpy(got+ngot,b,n);ngot+=n;}return 0;}
static size_t total;static unsigned sum;static int stop_at;
static int feed(void *c,const uint8_t *b,size_t n){size_t i;(void)c;for(i=0;i<n;i++)sum=sum*31+b[i];total+=n;return stop_at&&total>=(size_t)stop_at?1:0;}
static int dial(unsigned port){struct sockaddr_in a;int s=socket(AF_INET,SOCK_STREAM,0);memset(&a,0,sizeof a);a.sin_family=AF_INET;a.sin_port=htons(port);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);if(connect(s,(void *)&a,sizeof a)){close(s);return -1;}return s;}
static void *slow(void *v){int s=*(int *)v;static uint8_t b[65536];ssize_t r;static size_t n;usleep(300000);while((r=read(s,b,sizeof b))>0)n+=(size_t)r;return &n;}
int main(void){
 struct aa_wifi_net n5={"10.10.0.1","LIVI-cm5","secret123","02:00:5e:00:00:01",5277,5180,8},n2={"192.168.1.1","MMI","secret123","02:00:5e:00:00:01",5288,2432,8};struct aa_wifi x;int i,s,t,a=0;struct aa_net *n;pthread_t th;static uint8_t big[3000000];
 setvbuf(stdout,0,_IONBF,0);
 OK(!aa_wifi_begin(&x,&n5,w,0)&&ngot==11&&!memcmp(got,"\x00\x07\x00\x04\x08\x06\x10\x00\x20\xbc\x28",11),"5 GHz version request is the reference's");
 ngot=0;OK(!aa_wifi_begin(&x,&n2,w,0)&&ngot==13&&!memcmp(got+8,"\x18\x01\x20\x80\x13",5),"2.4 GHz is named");
 ngot=0;OK(!aa_wifi_feed(&x,(void *)"\x00",1)&&!ngot&&!aa_wifi_feed(&x,(void *)"\x04\x00\x05\x08\x06\x10\x00",7)&&x.state==AA_W_START&&!memcmp(got,"\x00\x10\x00\x01\x0a\x0b" "192.168.1.1\x10\xa8\x29",20),"answer in pieces, then the address goes out");
 ngot=0;OK(!aa_wifi_feed(&x,(void *)"\x00\x00\x00\x02",4)&&x.state==AA_W_TOLD&&got[3]==3&&!memcmp(got+4,"\x0a\x03MMI\x12\x09secret123\x1a\x11" "02:00:5e:00:00:01\x20\x08\x28\x00",39),"network details only when asked");
 ngot=0;OK(!aa_wifi_feed(&x,(void *)"\x00\x02\x00\x08\x08\x05\x00\x02\x00\x06\x08\x00",12)&&!memcmp(got,"\x00\x02\x00\x09\x08\x05",6)&&x.state==AA_W_JOINED,"ping answered, joined");
 OK(!aa_wifi_feed(&x,(void *)"\x00\x0b\x00\x06\x08\xfe\xff\xff\xff\xff\xff\xff\xff\xff\x01",15)&&x.state==AA_W_REFUSED&&x.status==-2,"refusal and its reason (-2 wrong channel)");
 aa_wifi_begin(&x,&n2,w,0);OK(aa_wifi_feed(&x,(void *)"\xff\xff\x00\x02",4)==0&&aa_wifi_feed(&x,(void *)"a",1)==-1,"far too long");
 refuse=1;OK(aa_wifi_begin(&x,&n2,w,0)==-1,"write fails");refuse=0;n2.name="123456789012345678901234567890123";OK(aa_wifi_begin(&x,&n2,w,0)==-1,"name too long");n2.name="MMI";
 {int k,out=dup(1);FILE *nul=freopen("/dev/null","w",stdout);(void)nul;srand(3);for(i=0;i<200000;i++){uint8_t b[60];int z=rand()%60;aa_wifi_begin(&x,&n2,w,0);ngot=0;for(k=0;k<z;k++)b[k]=(uint8_t)rand();if(z>4){b[0]=0;b[1]=(uint8_t)(rand()%(z-3));b[2]=0;b[3]=(uint8_t)(rand()%12);}aa_wifi_feed(&x,b,(size_t)z);}fflush(stdout);dup2(out,1);}
 puts("PASS 200000 damaged messages");
 OK(!aa_net_listen("0.0.0.0",40711),"never on every address");
 n=aa_net_listen("127.0.0.1",40711);OK(n&&aa_net_connect(n,1)==0,"waits");
 aa_net_expect(n,"10.0.0.9");s=dial(40711);usleep(50000);OK(aa_net_connect(n,2)==0,"stranger refused");close(s);
 aa_net_expect(n,"127.0.0.1");s=dial(40711);usleep(50000);OK(aa_net_connect(n,3)==1&&aa_net_connect(n,4)==1,"phone let in");t=dial(40711);OK(t<0,"second caller finds no door");
 OK(aa_net_read(n,feed,0,&a)==0,"nothing yet");{unsigned want=0;for(i=0;i<(int)sizeof big;i++)big[i]=(uint8_t)(i*7+i/251);for(i=0;i<50000;i++)want=want*31+big[i];write(s,big,50000);for(i=0;i<50&&total<50000;i++){aa_net_read(n,feed,0,&a);usleep(5000);}OK(total==50000&&sum==want,"50000 bytes in order");}
 {void *r;pthread_create(&th,0,slow,&s);i=aa_net_send(n,big,sizeof big);OK(!i,"3 MB to a slow phone");aa_net_close(n);pthread_join(th,&r);OK(*(size_t *)r==sizeof big,"all of it came");close(s);}
 n=aa_net_listen("127.0.0.1",40711);s=dial(40711);usleep(50000);aa_net_connect(n,1);OK(aa_net_send(n,big,sizeof big)==-1&&aa_net_gone(n),"phone that stops reading: ends after 8 s");close(s);aa_net_close(n);
 n=aa_net_listen("127.0.0.1",40711);s=dial(40711);usleep(50000);aa_net_connect(n,1);close(s);usleep(50000);OK(aa_net_read(n,feed,0,&a)==-1&&aa_net_send(n,big,sizeof big)==-1,"phone gone, no crash on writing");aa_net_close(n);
 n=aa_net_call("127.0.0.1",40712);OK(aa_net_connect(n,1)==0&&aa_net_connect(n,2)==0,"called, nobody there: tries again");
 {struct sockaddr_in q;int d=socket(AF_INET,SOCK_STREAM,0),one=1;memset(&q,0,sizeof q);q.sin_family=AF_INET;q.sin_port=htons(40712);q.sin_addr.s_addr=htonl(INADDR_LOOPBACK);setsockopt(d,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);if(bind(d,(void *)&q,sizeof q)||listen(d,1))perror("pretend phone");for(i=0;i<50&&(t=aa_net_connect(n,3000+100*i))==0;i++)usleep(2000);OK(t==1,"called, answered");close(d);}
 aa_net_close(n);printf(bad?"FAILED %d\n":"all passed\n",bad);return bad!=0;}
