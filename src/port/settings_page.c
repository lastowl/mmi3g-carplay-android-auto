/* SPDX-License-Identifier: GPL-3.0-only. See settings_page.h */
#include "settings_page.h"
#include "status_page.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
enum {R_BACK,R_MMI,R_NIGHT,R_PICTURE,R_ANDROID,R_AUTO,R_RECONNECT,ROWS};
static const char *const night_names[3]={"Automatic","Day","Night"},*const picture_names[3]={"Smoother","Balanced","Sharper"},*const android_names[2]={"Smoother","Sharper"},*const yes_no[2]={"Off","On"};
/* the file has the same form as the card's settings.txt, so the start script reads it too */
static const char *const night_words[3]={"phone","0","1"},*const picture_words[3]={"640x384","720x432","800x480"},*const android_words[2]={"640x384","800x480"};
static int needs_reconnect(const struct settings_page *p){return p->phone==1?p->now.picture!=p->in_use.picture:p->phone==2&&p->now.android!=p->in_use.android;}
static int there(const struct settings_page *p,int r){/* R_AUTO is not offered yet: the start of a session does not use it */
 return r==R_AUTO?0:r==R_BACK?p->phone!=0:r==R_RECONNECT?needs_reconnect(p):r==R_PICTURE?p->phone!=2:r==R_ANDROID?p->phone!=1:1;}
static int *value(struct settings_page *p,int r,int *n){*n=3;if(r==R_NIGHT)return &p->now.night;if(r==R_PICTURE)return &p->now.picture;*n=2;if(r==R_ANDROID)return &p->now.android;return r==R_AUTO?&p->now.automatic:NULL;}
void settings_load(struct settings_page *p,const char *file){
 char b[80],k[24],v[24];int i;FILE *f;memset(p,0,sizeof *p);p->now.automatic=1;p->now.android=1;
 f=file?fopen(file,"r"):NULL;
 if(f){while(fgets(b,sizeof b,f))if(sscanf(b,"%23s %23s",k,v)==2){
   if(!strcmp(k,"NIGHT")){for(i=0;i<3;i++)if(!strcmp(v,night_words[i]))p->now.night=i;}
   else if(!strcmp(k,"SIZE")){for(i=0;i<3;i++)if(!strcmp(v,picture_words[i]))p->now.picture=i;}
   else if(!strcmp(k,"ANDROID_SIZE")){for(i=0;i<2;i++)if(!strcmp(v,android_words[i]))p->now.android=i;}
   else if(!strcmp(k,"AUTOSHOW")&&(v[0]=='0'||v[0]=='1')&&!v[1])p->now.automatic=v[0]-'0';}
  fclose(f);}
 p->in_use=p->now;
}
int settings_save(const struct settings_page *p,const char *file){
 char t[256];FILE *f;int bad;if(!file||strlen(file)>240)return -1;
 snprintf(t,sizeof t,"%s.new",file);f=fopen(t,"w");if(!f)return -1;
 bad=fprintf(f,"NIGHT %s\nSIZE %s\nANDROID_SIZE %s\nAUTOSHOW %d\n",night_words[p->now.night],picture_words[p->now.picture],android_words[p->now.android],p->now.automatic)<0;
 bad|=fflush(f)||fsync(fileno(f));bad|=fclose(f);
 if(bad||rename(t,file)){unlink(t);return -1;}
 return 0;
}
void settings_open(struct settings_page *p,int phone){p->phone=phone;p->editing=0;p->row=phone?R_BACK:R_NIGHT;}
enum settings_do settings_turn(struct settings_page *p,int c){
 int r,n,*v,step=c>0?1:-1;if(!c)return SETTINGS_NOTHING;
 if(p->editing){v=value(p,p->row,&n);r=*v+c;r=r<0?0:r>=n?n-1:r;if(r==*v)return SETTINGS_NOTHING;*v=r;return SETTINGS_REDRAW;}
 for(r=p->row;c;c-=step){int q=r+step;while(q>=0&&q<ROWS&&!there(p,q))q+=step;if(q<0||q>=ROWS)break;r=q;}
 if(r==p->row)return SETTINGS_NOTHING;
 p->row=r;return SETTINGS_REDRAW;
}
enum settings_do settings_press(struct settings_page *p){
 int n,*v;
 if(p->row==R_BACK)return SETTINGS_BACK;
 if(p->row==R_MMI)return SETTINGS_TO_MMI;
 if(p->row==R_RECONNECT)return SETTINGS_RECONNECT;
 v=value(p,p->row,&n);if(!v)return SETTINGS_NOTHING;
 if(!p->editing){p->editing=1;p->before=*v;return SETTINGS_REDRAW;}
 p->editing=0;return p->row==R_NIGHT&&*v!=p->before?SETTINGS_NIGHT:SETTINGS_REDRAW;
}
enum settings_do settings_back(struct settings_page *p){
 int n,*v=value(p,p->row,&n);
 if(p->editing){p->editing=0;if(v)*v=p->before;return SETTINGS_REDRAW;}
 return p->phone?SETTINGS_BACK:SETTINGS_TO_MMI;
}
void settings_render(const struct settings_page *p,unsigned char *b){
 static const char *const names[ROWS]={"","Go to the MMI","Day or night","Picture","Picture","Come to the front when a phone connects","Reconnect now to use the new picture"};
 int r,y=66,i;
 mmi_page_begin(b,"Phone settings");
 for(r=0;r<ROWS;r++){
  const char *name=names[r],*v=NULL;int here=r==p->row,x;
  if(!there(p,r))continue;
  if(r==R_BACK)name=p->phone==2?"Back to Android Auto":"Back to CarPlay";
  if(r==R_NIGHT)v=night_names[p->now.night];
  if(r==R_PICTURE)v=picture_names[p->now.picture];
  if(r==R_ANDROID)v=android_names[p->now.android];
  if(!p->phone&&r==R_PICTURE)name="Picture for CarPlay";
  if(!p->phone&&r==R_ANDROID)name="Picture for Android Auto";
  if(r==R_AUTO)v=yes_no[p->now.automatic];
  /* the row under the knob, in the MMI's own amber */
  if(here&&!p->editing)mmi_page_box(b,12,y,776,42,96,72,172);else mmi_page_box(b,12,y,776,42,30,128,128);
  mmi_page_text(b,28,y+6,1,name,here?240:200);
  if(v){char t[40];if(here&&p->editing)snprintf(t,sizeof t,"< %s >",v);else snprintf(t,sizeof t,"%s",v);
   x=772-mmi_page_width(1,t);if(here&&p->editing)mmi_page_box(b,(x-12)&~1,y,788-((x-12)&~1),42,96,72,172);mmi_page_text(b,x,y+6,1,t,here?240:170);}
  y+=46;
 }
 y=356;
 if(!p->phone)mmi_page_text(b,28,y,1,"Connect your phone with the cable to start.",220);
 else for(i=0;i<4;i++)if(p->status[i][0])mmi_page_text(b,28+(i&1)*380,y+(i>>1)*26,0,p->status[i],225);
}
