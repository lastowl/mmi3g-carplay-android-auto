/* SPDX-License-Identifier: GPL-3.0-or-later
 * The Bluetooth half of wireless Android Auto: the phone called the car, /dev/spp0 is that channel. Over it the phone is told where we listen
 * and which Wi-Fi to join (aa_wifi.h). MMI_ANDROID_BT=DEVICE ("fd:3": already open), MMI_ANDROID_WIFI=settings file
 * (ssid= pass= channel= bssid= crypto=; only read here, never shown). */
#ifndef MMI_AA_AIR_H
#define MMI_AA_AIR_H
#include "aa_wifi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <errno.h>
static struct {int fd,own,on;char set[5][80];struct aa_wifi w;struct aa_wifi_net net;uint64_t since;const char *why;} aab={-1,0,0,{{0}},{0},{0},0,NULL};
static int aab_write(void *c,const uint8_t *b,size_t n){int tries=0;(void)c;
 while(n){ssize_t k=write(aab.fd,b,n);if(k>0){b+=k;n-=(size_t)k;tries=0;}else if(k<0&&errno!=EAGAIN&&errno!=EINTR)return -1;else if(++tries>100)return -1;else usleep(10000);}return 0;}
/* 0: nothing to do here or started; -1: aab.why */
static int aab_open(const char *ip,unsigned port,uint64_t now){
 static const char *const key[5]={"ssid","pass","channel","bssid","crypto"};const char *d=getenv("MMI_ANDROID_BT"),*p=getenv("MMI_ANDROID_WIFI");char l[160];FILE *f;int i,ch;struct termios t;
 static char addr[16];memset(&aab,0,sizeof aab);aab.fd=-1;if(!d||!*d)return 0;
 if(!p||!(f=fopen(p,"r"))){aab.why="wifi_settings";return -1;}
 while(fgets(l,sizeof l,f)){char *e=strchr(l,'=');l[strcspn(l,"\r\n")]=0;if(!e)continue;*e++=0;for(i=0;i<5;i++)if(!strcmp(l,key[i]))snprintf(aab.set[i],sizeof aab.set[i],"%s",e);}
 fclose(f);memset(l,0,sizeof l);
 ch=atoi(aab.set[2]);snprintf(addr,sizeof addr,"%s",ip);
 aab.net.ip=addr;aab.net.port=port;aab.net.name=aab.set[0];aab.net.password=aab.set[1];aab.net.bssid=aab.set[3];
 aab.net.mhz=ch<1?2437:ch==14?2484:ch<14?2407u+5u*(unsigned)ch:5000u+5u*(unsigned)ch;
 aab.net.security=atoi(aab.set[4])>=6?8:12; /* Audi's numbers: 4 and 5 are the older WPA */
 if(!strncmp(d,"fd:",3))aab.fd=atoi(d+3);else{aab.fd=open(d,O_RDWR|O_NONBLOCK|O_NOCTTY);aab.own=1;}
 if(aab.fd<0){printf("android_bluetooth=open errno=%d\n",errno);aab.why="bluetooth_open";return -1;}
 if(isatty(aab.fd)&&!tcgetattr(aab.fd,&t)){t.c_iflag=0;t.c_oflag=0;t.c_lflag=0;t.c_cflag=(t.c_cflag&~(CSIZE|PARENB))|CS8|CREAD|CLOCAL;t.c_cc[VMIN]=1;t.c_cc[VTIME]=0;tcsetattr(aab.fd,TCSANOW,&t);}
 if(aa_wifi_begin(&aab.w,&aab.net,aab_write,NULL)){aab.why="wifi_settings";return -1;}
 aab.on=1;aab.since=now;printf("android_bluetooth=told_version mhz=%u security=%d\n",aab.net.mhz,aab.net.security);return 0;}
/* while waiting for the phone's call and during the session: answers questions and pings. -1: no use waiting for the phone */
static int aab_step(uint64_t now){uint8_t b[512];ssize_t n;int i;
 if(!aab.on)return 0;
 for(i=0;i<8&&(n=read(aab.fd,b,sizeof b))>0;i++)if(aa_wifi_feed(&aab.w,b,(size_t)n)){aab.why="bluetooth_protocol";aab.on=0;return -1;}
 if(i<8&&(n==0||(n<0&&errno!=EAGAIN&&errno!=EINTR))&&access(getenv("MMI_ANDROID_BT"),F_OK)&&aab.own){puts("android_bluetooth=phone_hung_up");aab.why="phone_hung_up";aab.on=0;return aab.w.state==AA_W_JOINED?0:-1;}
 if(aab.w.state==AA_W_REFUSED){printf("android_bluetooth=refused status=%d\n",aab.w.status);aab.why="phone_refused_wifi";aab.on=0;return -1;}
 if(aab.w.state==AA_W_VERSION&&now-aab.since>5000){aab.since=now;puts("android_bluetooth=no_version_answer");if(aa_wifi_go_on(&aab.w)){aab.why="bluetooth_write";aab.on=0;return -1;}}
 return 0;}
static void aab_close(void){if(aab.own&&aab.fd>=0)close(aab.fd);aa_wifi_end(&aab.w);memset(aab.set,0,sizeof aab.set);aab.fd=-1;aab.on=0;}
#endif
