/* aa_air.h over a socket pair: the phone is told the right network, asked only when it asks, and failures end the wait */
#include <stdint.h>
#include <time.h>
#include <sys/socket.h>
#include "aa_air.h"
static int bad;static void is(const char *n,int ok){printf("%s %s\n",ok?"PASS":"FAIL",n);bad|=!ok;}
static int got(int fd,uint8_t *b){usleep(5000);int n=(int)recv(fd,b,600,MSG_DONTWAIT);return n;}
static int sv[2];static char env[20];
static void begin(const char *set,const char *dir){char p[200];FILE *f;snprintf(p,200,"%s/set",dir);f=fopen(p,"w");fputs(set,f);fclose(f);setenv("MMI_ANDROID_WIFI",p,1);
 socketpair(AF_UNIX,SOCK_STREAM,0,sv);fcntl(sv[0],F_SETFL,O_NONBLOCK);snprintf(env,20,"fd:%d",sv[0]);setenv("MMI_ANDROID_BT",env,1);}
int main(int c,char **v){uint8_t b[600];int n;const char *S="ssid=MMI=Test\npass=secret=123 \nchannel=6\ncrypto=7\nname=MMI\nbssid=02:00:5e:00:00:01\n";(void)c;
 is("wired: nothing happens",!aab_open("192.168.1.1",5288,0)&&!aab_step(1));
 begin(S,v[1]);is("starts",!aab_open("192.168.1.1",5288,1000));n=got(sv[1],b);is("version question, 2437 MHz",n==13&&!memcmp(b+8,"\x18\x01\x20\x85\x13",5));
 is("waits",!aab_step(2000)&&got(sv[1],b)<=0);write(sv[1],"\x00\x04\x00\x05\x08\x06\x10\x00",8);is("answer taken",!aab_step(2100));n=got(sv[1],b);is("address",n==20&&b[3]==1&&!memcmp(b+6,"192.168.1.1",11));
 write(sv[1],"\x00\x00\x00\x02",4);aab_step(2200);n=got(sv[1],b);is("network as set, = and trailing space kept",n>40&&b[3]==3&&!memcmp(b+6,"MMI=Test",8)&&!memcmp(b+16,"secret=123 ",11)&&!memcmp(b+n-4,"\x20\x08\x28\x00",4));
 write(sv[1],"\x00\x02\x00\x08\x08\x05",6);aab_step(2300);is("ping",got(sv[1],b)==6&&b[3]==9);
 write(sv[1],"\x00\x02\x00\x06\x08\x00",6);is("joined",!aab_step(2400)&&aab.w.state==AA_W_JOINED);aab_close();is("password forgotten",!aab.set[1][0]);close(sv[0]);close(sv[1]);
 begin("ssid=A\npass=12345678\nchannel=14\ncrypto=5\nbssid=02:00:5e:00:00:01\n",v[1]);is("old WPA",!aab_open("192.168.1.1",5288,0)&&aab.net.security==12&&aab.net.mhz==2484);got(sv[1],b);
 is("no version answer: goes on after 5 s",!aab_step(5001)&&got(sv[1],b)==20);write(sv[1],"\x00\x0b\x00\x06\x08\xfe\xff\xff\xff\xff\xff\xff\xff\xff\x01",15);is("refusal ends the wait",aab_step(5100)==-1&&!strcmp(aab.why,"phone_refused_wifi"));aab_close();close(sv[0]);close(sv[1]);
 begin("ssid=A\npass=12345678\n",v[1]);is("no card address: refused",aab_open("192.168.1.1",5288,0)==-1);aab_close();close(sv[0]);close(sv[1]);
 begin(S,v[1]);setenv("MMI_ANDROID_BT","/nonexistent/spp0",1);is("device gone",aab_open("192.168.1.1",5288,0)==-1&&!strcmp(aab.why,"bluetooth_open"));aab_close();
 return bad;}
