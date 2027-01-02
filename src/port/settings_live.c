/* SPDX-License-Identifier: GPL-3.0-only. See settings_live.h */
#include "settings_live.h"
#include "gf_stream.h"
#include "quiet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
static struct settings_page sp;static unsigned char *buf;static int up;
static const char *file(void){const char *e=getenv("MMI_USER_SETTINGS");return e&&*e?e:NULL;}
int settings_live_can(void){return file()!=NULL;}
int settings_live_up(void){return up;}
static int draw(void){settings_render(&sp,buf);return mmi_page_show(buf);}
int settings_live_open(struct panel *p,int phone,unsigned rate){
 const char *v=getenv("MMI_VERSION"),*size=getenv("MMI_SIZE"),*android=getenv("MMI_ANDROID_SIZE");
 if(up||!file()||(!buf&&!(buf=malloc(800*480*3/2))))return -1;
 settings_load(&sp,file());
 /* what this connection really uses, whatever the file says now */
 if(size)sp.in_use.picture=!strcmp(size,"800x480")?2:!strcmp(size,"720x432")?1:0;
 if(android)sp.in_use.android=strcmp(android,"640x384")!=0;
 settings_open(&sp,phone);
 /* updates: the start script does the looking and the installing. After a look it gives a file: the version that was found or "-", then up to two lines */
 {const char *e=getenv("MMI_UPDATE"),*n=getenv("MMI_UPDATE_NOTE");FILE *f;int i;
  sp.update=!phone&&e&&*e=='1';f=sp.update&&n?fopen(n,"r"):NULL;
  if(f){if(fgets(sp.update_to,sizeof sp.update_to,f)){sp.update_to[strcspn(sp.update_to,"\r\n")]=0;if(sp.update_to[0]>='0'&&sp.update_to[0]<='9')sp.update=2;
    for(i=0;i<2&&fgets(sp.update_note[i],sizeof sp.update_note[i],f);i++)sp.update_note[i][strcspn(sp.update_note[i],"\r\n")]=0;settings_at_update(&sp);}
   fclose(f);}}
 if(!phone&&v&&*v)snprintf(sp.status[0],sizeof sp.status[0],"Version %.40s",v);
 /* how the wireless side is doing, one plain line from the start script */
 {const char *n=getenv("MMI_AIR_NOTE");FILE *f=!phone&&sp.now.air&&n?fopen(n,"r"):NULL;if(f){if(fgets(sp.status[2],sizeof sp.status[2],f))sp.status[2][strcspn(sp.status[2],"\r\n")]=0;fclose(f);}}
 if(phone){
  snprintf(sp.status[0],sizeof sp.status[0],"%s connected",phone==2?"Android phone":"iPhone");
  snprintf(sp.status[1],sizeof sp.status[1],"%u pictures a second before this page",rate);
  if(v&&*v)snprintf(sp.status[2],sizeof sp.status[2],"Version %.40s",v);
 }
 if(draw()){puts("settings=not_shown");mmi_page_end();return -1;}
 up=1;p->page=1;p->page_was=p->knob.buttons;p->page_turns=p->page_presses=p->page_backs=0;
 printf("settings=open phone=%d\n",phone);return 0;
}
void settings_live_close(struct panel *p){
 if(!up)return;
 up=0;p->page=0;mmi_page_end();
 puts("settings=closed");
}
enum settings_do settings_live_step(struct panel *p,int *night){
 int turns=p->page_turns,press=p->page_presses,back=p->page_backs;enum settings_do a,end=SETTINGS_NOTHING;int again=0;
 if(!up)return SETTINGS_NOTHING;
 p->page_turns=p->page_presses=p->page_backs=0;
 if(turns&&settings_turn(&sp,turns)==SETTINGS_REDRAW)again=1;
 while(end==SETTINGS_NOTHING&&(press>0||back>0)){
  int was_editing=sp.editing;
  if(press>0){press--;a=settings_press(&sp);if(was_editing&&!sp.editing)printf("settings=saved rc=%d night=%d picture=%d android=%d\n",settings_save(&sp,file()),sp.now.night,sp.now.picture,sp.now.android);}
  else{back--;a=settings_back(&sp);}
  if(a==SETTINGS_REDRAW)again=1;
  else if(a==SETTINGS_NIGHT){again=1;if(night)*night=sp.now.night;end=SETTINGS_NIGHT;}
  else if(a!=SETTINGS_NOTHING)end=a;
 }
 if(again&&(end==SETTINGS_NOTHING||end==SETTINGS_NIGHT)&&draw())return SETTINGS_BACK;
 return end;
}
static int nowhere(void *c,const unsigned char *b,size_t n){(void)c;(void)b;(void)n;return 0;}
extern volatile int mmi_live_stop;
/* How long from the press on our row to the page on the screen, in whole seconds: the time of the file that the press makes.
   -1: opened in another way. Taking the file is right too, the press has been answered. */
static long waited(time_t pressed){return pressed?(long)(time(NULL)-pressed):-1;}
static time_t press_time(void){
 const char *f=getenv("MMI_REQUEST");struct stat s;
 if(!f||!*f||stat(f,&s))return 0;
 unlink(f);return s.st_mtime;
}
int settings_live_alone(struct mmi_video_output *out,const char *end){
 time_t pressed=press_time();
 struct panel p;struct timespec t,nap={0,20000000L};uint64_t now=0,touched=0;const char *why="?";
 memset(&p,0,sizeof p);p.fd=-1;p.seq=1; /* seq: no phone waits for a first message, so the menus may be kept still at once */
 mmi_status_attach(out);
 if(settings_live_open(&p,0,0))return -1;
 printf("settings_shown press_to_page_s=%ld\n",waited(pressed));fflush(stdout);
 for(;;){
  enum settings_do a;
  if(clock_gettime(CLOCK_MONOTONIC,&t)){why="clock";break;}
  now=(uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;if(!touched)touched=now;
  panel_step(&p,now,mmi_panel_owned,nowhere,NULL);
  if(p.page_turns||p.page_presses||p.page_backs)touched=now;
  a=settings_live_step(&p,NULL);
  if(a==SETTINGS_BACK||a==SETTINGS_TO_MMI){why="chosen";break;}
  if(a==SETTINGS_UPDATE){why=sp.update==2?"update_install":"update_look";break;}
  if(p.hidden||p.leave){why="another_button";break;}
  if(p.disabled||p.quiet_stuck){why="panel";break;}
  if(mmi_live_stop){why="stopped";break;}
  if(end&&!access(end,F_OK)){why="phone";break;}
  if(now-touched>60000){why="untouched";break;}
  nanosleep(&nap,NULL);
 }
 printf("settings_end=%s clicks=%u\n",why,p.accepted);
 panel_close(&p);settings_live_close(&p);mmi_page_finish();
 return p.quiet?1:0;
}
