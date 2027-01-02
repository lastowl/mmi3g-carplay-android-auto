/* SPDX-License-Identifier: GPL-3.0-only. See settings_page.h */
#include <stdlib.h>
#include "settings_page.h"
#include "status_page.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
enum {R_BACK,R_MMI,R_NIGHT,R_PICTURE,R_ANDROID,R_AUTO,R_MORE,R_GPS,R_NAV,R_NET,R_ANET,R_AIR,R_MAPS,R_ONLINE,R_UPDATE,R_RECONNECT,ROWS};
static const char *const night_names[3]={"Automatic","Day","Night"},*const picture_names[3]={"Smoother","Balanced","Sharper"},*const android_names[2]={"Smoother","Sharper"},*const yes_no[2]={"Off","On"};
/* the file has the same form as the card's settings.txt, so the start script reads it too */
static const char *const night_words[3]={"phone","0","1"},*const picture_words[3]={"640x384","720x432","800x480"},*const android_words[2]={"640x384","800x480"};
static int needs_reconnect(const struct settings_page *p){
 if(p->phone&&(p->now.gps!=p->in_use.gps||p->now.nav!=p->in_use.nav||(p->phone==1&&p->now.net!=p->in_use.net)||(p->phone==2&&p->now.android_net!=p->in_use.android_net)))return 1;
 return p->phone==1?p->now.picture!=p->in_use.picture:p->phone==2&&p->now.android!=p->in_use.android;}
static int there(const struct settings_page *p,int r){/* R_AUTO is not offered yet: the start of a session does not use it */
 if(r==R_MAPS){const char *e=getenv("MMI_MAPS_READY");if(!e||strcmp(e,"1"))return 0;} /* not offered until it works */
 if(r==R_ONLINE||r==R_UPDATE)return p->extra&&p->update&&!p->phone; /* never during a session */
 if(r>=R_GPS&&r<=R_MAPS)return p->extra&&(r!=R_NET||p->phone!=2)&&(r!=R_ANET||p->phone!=1);
 if(p->extra)return r==R_BACK||(r==R_RECONNECT&&needs_reconnect(p));
 return r==R_AUTO?0:r==R_BACK?p->phone!=0:r==R_RECONNECT?needs_reconnect(p):r==R_PICTURE?p->phone!=2:r==R_ANDROID?p->phone!=1:1;}
static int *value(struct settings_page *p,int r,int *n){*n=3;if(r==R_NIGHT)return &p->now.night;if(r==R_PICTURE)return &p->now.picture;*n=2;if(r==R_ANDROID)return &p->now.android;if(r==R_GPS)return &p->now.gps;if(r==R_ONLINE)return &p->now.online;if(r==R_NAV)return &p->now.nav;if(r==R_NET)return &p->now.net;if(r==R_ANET)return &p->now.android_net;if(r==R_AIR)return &p->now.air;if(r==R_MAPS)return &p->now.maps;return r==R_AUTO?&p->now.automatic:NULL;}
void settings_load(struct settings_page *p,const char *file){
 char b[80],k[24],v[24];int i;FILE *f;memset(p,0,sizeof *p);p->now.automatic=1;p->now.android=1;
 f=file?fopen(file,"r"):NULL;
 if(f){while(fgets(b,sizeof b,f))if(sscanf(b,"%23s %23s",k,v)==2){
   if(!strcmp(k,"NIGHT")){for(i=0;i<3;i++)if(!strcmp(v,night_words[i]))p->now.night=i;}
   else if(!strcmp(k,"SIZE")){for(i=0;i<3;i++)if(!strcmp(v,picture_words[i]))p->now.picture=i;}
   else if(!strcmp(k,"ANDROID_SIZE")){for(i=0;i<2;i++)if(!strcmp(v,android_words[i]))p->now.android=i;}
   else if(!strcmp(k,"AUTOSHOW")&&(v[0]=='0'||v[0]=='1')&&!v[1])p->now.automatic=v[0]-'0';
   else if((v[0]=='0'||v[0]=='1')&&!v[1]){if(!strcmp(k,"UPDATES"))p->now.online=v[0]-'0';else if(!strcmp(k,"GPS"))p->now.gps=v[0]-'0';else if(!strcmp(k,"NAV"))p->now.nav=v[0]-'0';else if(!strcmp(k,"INTERNET"))p->now.net=v[0]-'0';else if(!strcmp(k,"ANDROID_INTERNET"))p->now.android_net=v[0]-'0';else if(!strcmp(k,"AIR"))p->now.air=v[0]-'0';else if(!strcmp(k,"MAPS"))p->now.maps=v[0]-'0';}}
  fclose(f);}
 p->in_use=p->now;
}
int settings_save(const struct settings_page *p,const char *file){
 char t[256];FILE *f;int bad;if(!file||strlen(file)>240)return -1;
 snprintf(t,sizeof t,"%s.new",file);f=fopen(t,"w");if(!f)return -1;
 bad=fprintf(f,"NIGHT %s\nSIZE %s\nANDROID_SIZE %s\nAUTOSHOW %d\nGPS %d\nNAV %d\nINTERNET %d\nANDROID_INTERNET %d\nAIR %d\nMAPS %d\nUPDATES %d\n",night_words[p->now.night],picture_words[p->now.picture],android_words[p->now.android],p->now.automatic,p->now.gps,p->now.nav,p->now.net,p->now.android_net,p->now.air,p->now.maps,p->now.online)<0;
 bad|=fflush(f)||fsync(fileno(f));bad|=fclose(f);
 if(bad||rename(t,file)){unlink(t);return -1;}
 return 0;
}
void settings_open(struct settings_page *p,int phone){p->phone=phone;p->editing=p->extra=0;p->row=phone?R_BACK:R_NIGHT;}
void settings_at_update(struct settings_page *p){if(p->update&&!p->phone){p->extra=1;p->row=R_UPDATE;}}
enum settings_do settings_turn(struct settings_page *p,int c){
 int r,n,*v,step=c>0?1:-1;if(!c)return SETTINGS_NOTHING;
 if(p->editing){v=value(p,p->row,&n);r=*v+c;r=r<0?0:r>=n?n-1:r;if(r==*v)return SETTINGS_NOTHING;*v=r;return SETTINGS_REDRAW;}
 for(r=p->row;c;c-=step){int q=r+step;while(q>=0&&q<ROWS&&!there(p,q))q+=step;if(q<0||q>=ROWS)break;r=q;}
 if(r==p->row)return SETTINGS_NOTHING;
 p->row=r;return SETTINGS_REDRAW;
}
enum settings_do settings_press(struct settings_page *p){
 int n,*v;
 if(p->extra&&p->row==R_BACK){p->extra=0;p->row=R_MORE;return SETTINGS_REDRAW;}
 if(p->row==R_MORE){p->extra=1;p->row=R_GPS;return SETTINGS_REDRAW;}
 if(p->row==R_BACK)return SETTINGS_BACK;
 if(p->row==R_MMI)return SETTINGS_TO_MMI;
 if(p->row==R_RECONNECT)return SETTINGS_RECONNECT;
 if(p->row==R_UPDATE)return SETTINGS_UPDATE;
 v=value(p,p->row,&n);if(!v)return SETTINGS_NOTHING;
 if(!p->editing){p->editing=1;p->before=*v;return SETTINGS_REDRAW;}
 p->editing=0;return p->row==R_NIGHT&&*v!=p->before?SETTINGS_NIGHT:SETTINGS_REDRAW;
}
enum settings_do settings_back(struct settings_page *p){
 int n,*v=value(p,p->row,&n);
 if(p->editing){p->editing=0;if(v)*v=p->before;return SETTINGS_REDRAW;}
 if(p->extra){p->extra=0;p->row=R_MORE;return SETTINGS_REDRAW;}
 return p->phone?SETTINGS_BACK:SETTINGS_TO_MMI;
}
void settings_render(const struct settings_page *p,unsigned char *b){
 static const char *const names[ROWS]={"","Go to the MMI","Day or night","Picture","Picture","Come to the front when a phone connects","More settings","Use the car's GPS","Directions in the driver's display","Internet for the MMI","Internet for the MMI","Connect phones without the cable","Google Earth in the car's navigation","Look for new versions online","Look for an update now","Reconnect now to use the change"};
 char install[48];int r,y=66,i,high=42; /* more settings has more rows and a note below them */
 if(p->extra){for(i=r=0;r<ROWS;r++)i+=there(p,r);if(i>6)high=36;if(i>7)high=33;}
 mmi_page_begin(b,p->extra?"More settings":"Phone settings");
 if(!p->phone&&!p->extra){ /* first thing to read: why there is no CarPlay or Android Auto */
  mmi_page_text(b,28,66,1,"No phone connected",240);
  mmi_page_text(b,28,96,1,p->now.air?"Connect the cable, or keep the phone near with Bluetooth on.":"Connect your phone with the cable to start.",200);
  y=126;
 }
 for(r=0;r<ROWS;r++){
  const char *name=names[r],*v=NULL;int here=r==p->row,x;
  if(!there(p,r))continue;
  if(r==R_BACK)name=p->extra?"Back":p->phone==2?"Back to Android Auto":"Back to CarPlay";
  if(r==R_UPDATE&&p->update==2){snprintf(install,sizeof install,"Install version %s",p->update_to);name=install;}
  if(r==R_NIGHT)v=night_names[p->now.night];
  if(r==R_PICTURE)v=picture_names[p->now.picture];
  if(r==R_ANDROID)v=android_names[p->now.android];
  if(!p->phone&&r==R_PICTURE)name="Picture for CarPlay";
  if(!p->phone&&r==R_ANDROID)name="Picture for Android Auto";
  if(!p->phone&&r==R_NET)name="Internet from the iPhone";
  if(!p->phone&&r==R_ANET)name="Internet from an Android phone";
  if(r==R_ANET)v=yes_no[p->now.android_net];
  if(r==R_ONLINE)v=yes_no[p->now.online];
  if(r==R_AIR)v=yes_no[p->now.air];
  if(r==R_MAPS)v=yes_no[p->now.maps];
  if(r==R_GPS)v=yes_no[p->now.gps];
  if(r==R_NAV)v=yes_no[p->now.nav];
  if(r==R_NET)v=yes_no[p->now.net];
  if(r==R_AUTO)v=yes_no[p->now.automatic];
  /* the row under the knob, in the MMI's own amber */
  if(here&&!p->editing)mmi_page_box(b,12,y,776,high,96,72,172);else mmi_page_box(b,12,y,776,high,30,128,128);
  mmi_page_text(b,28,y+(high-30)/2,1,name,here?240:200);
  if(v){char t[40];if(here&&p->editing)snprintf(t,sizeof t,"< %s >",v);else snprintf(t,sizeof t,"%s",v);
   x=772-mmi_page_width(1,t);if(here&&p->editing)mmi_page_box(b,(x-12)&~1,y,788-((x-12)&~1),high,96,72,172);mmi_page_text(b,x,y+(high-30)/2,1,t,here?240:170);}
  y+=high+4;
 }
 if(p->extra){
  static const char *const why[6][2]={{"The phone uses the car's position. Helpful when the","phone lies where it has poor reception."},{"Shows the phone's next turn, only while the car's own","navigation is not guiding."},{"Uses the iPhone's mobile data. Turn on Personal Hotspot","on the iPhone. Being tested."},{"Needs USB debugging, which gives the car wide access to the","phone. Turn it off on the phone when not used. Being tested."},{"Uses Bluetooth and the car's own Wi-Fi. Turn on Wi-Fi in the","MMI and pair the phone there first. Being tested."},{"Needs the phone's internet. Used after the MMI is restarted.","Unofficial: Google may stop it at any time. Being tested."}};
  if(p->row==R_UPDATE)for(i=0;i<2;i++)mmi_page_text(b,28,y+12+24*i,0,p->update_note[i][0]?p->update_note[i]:p->update_note[0][0]?"":i?"and for one that was fetched online.":"Looks on an SD card with our update file,",200);
  if(p->row==R_ONLINE){mmi_page_text(b,28,y+12,0,"Needs the phone's internet, chosen above. About 7 MB for a new version.",200);mmi_page_text(b,28,y+36,0,"Nothing is sent about you or the car, and nothing is installed by itself.",200);}
  if(p->row>=R_GPS&&p->row<=R_MAPS){mmi_page_text(b,28,y+12,0,why[p->row-R_GPS][0],200);mmi_page_text(b,28,y+36,0,why[p->row-R_GPS][1],200);}
 }
 y=356;
 for(i=0;i<4&&!p->extra;i++)if(p->status[i][0])mmi_page_text(b,28+(i&1)*380,y+(i>>1)*26,0,p->status[i],225);
}
