/* SPDX-License-Identifier: GPL-3.0-or-later. See navfile.h */
#include "navfile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifndef NAV_PATH
#define NAV_PATH NAV_FILE
#endif
static struct dn_state nav;static unsigned beat,told;static int active,fresh;static uint64_t written;static char last[DN_RECORD],now_text[DN_RECORD];
static uint64_t ms(void){struct timespec t;return clock_gettime(CLOCK_MONOTONIC,&t)?0:(uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;}
int navfile_on(void){static int on=-1;if(on<0){const char *e=getenv("MMI_NAV");on=e&&*e=='1'&&!e[1];}return on;}
void navfile_start(void){if(!navfile_on())return;dn_init(&nav,1);last[0]=0;active=fresh=0;written=0;unlink(NAV_PATH);}
void navfile_message(int android,unsigned id,const uint8_t *b,size_t n){
 int r;if(!navfile_on())return;
 r=android?dn_android(&nav,id,b,n):dn_iap2(&nav,id,b,n);
 if(told<60||r<0){if(told<200)printf("nav_message id=%04x bytes=%u rc=%d\n",id,(unsigned)n,r);told++;}
 if(r>0)fresh=1;
}
void navfile_tick(void){
 uint64_t t;int changed;
 if(!navfile_on()||(!fresh&&!active))return;
 t=ms();if(written&&t-written<500)return; /* a burst of turns becomes one record */
 if(!fresh&&t-written<1500)return;
 fresh=0;if(!dn_record(&nav,now_text,sizeof now_text))return;
 changed=strcmp(now_text,last)!=0;active=nav.phase!=DN_NONE;
 if(!changed&&t-written<1500){fresh=active;return;}
 if(!changed&&!active)return;
 if(dn_write(NAV_PATH,++beat,now_text)&&told++<200)puts("nav_file=write_failed");
 if(changed&&beat<20)printf("nav_file=%s beat=%u\n",active?"route":"no_route",beat);
 strcpy(last,now_text);written=t?t:1;
}
void navfile_end(void){if(!navfile_on())return;unlink(NAV_PATH);active=fresh=0;last[0]=0;}
