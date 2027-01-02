#include "settings_page.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad;static unsigned char b[800*480*3/2];
#define OK(c) do{if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static void pic(const char *d,const char *n,struct settings_page *p){char f[300];FILE *o;settings_render(p,b);snprintf(f,300,"%s/%s.yuv",d,n);o=fopen(f,"wb");fwrite(b,1,sizeof b,o);fclose(o);}
static int maps;
int main(int c,char **v){maps=getenv("MMI_MAPS_READY")!=NULL;
 struct settings_page p,q;char f[300];FILE *o;int i;(void)c;snprintf(f,300,"%s/user.txt",v[1]);remove(f);
 settings_load(&p,f);OK(p.now.automatic==1&&!p.now.night&&!p.now.picture);
 settings_open(&p,0);pic(v[1],"none",&p);OK(settings_back(&p)==SETTINGS_TO_MMI);OK(settings_turn(&p,-9)==SETTINGS_REDRAW&&settings_press(&p)==SETTINGS_TO_MMI);
 settings_open(&p,1);strcpy(p.status[0],"iPhone connected");strcpy(p.status[1],"28 pictures a second");strcpy(p.status[2],"Sound: working");strcpy(p.status[3],"Version home-1");
 OK(settings_press(&p)==SETTINGS_BACK);OK(settings_back(&p)==SETTINGS_BACK);pic(v[1],"phone",&p);
 settings_turn(&p,3);OK(settings_press(&p)==SETTINGS_REDRAW&&p.editing);OK(settings_turn(&p,9)==SETTINGS_REDRAW&&p.now.picture==2);pic(v[1],"edit",&p);
 OK(settings_back(&p)==SETTINGS_REDRAW&&p.now.picture==0&&!p.editing);
 settings_press(&p);settings_turn(&p,1);OK(settings_press(&p)==SETTINGS_REDRAW);settings_turn(&p,9);OK(settings_press(&p)==SETTINGS_RECONNECT);pic(v[1],"again",&p);
 settings_turn(&p,-9);settings_turn(&p,2);OK(p.row==2);settings_press(&p);settings_turn(&p,2);OK(settings_press(&p)==SETTINGS_NIGHT);
 OK(!settings_save(&p,f));settings_load(&q,f);OK(!memcmp(&q.now,&p.now,sizeof q.now)&&q.now.night==2&&q.now.picture==1);
 o=fopen(f,"w");fputs("NIGHT 77\nSIZE 9x9\nAUTOSHOW 5\n\x01\xff junk\nSIZE",o);fclose(o);settings_load(&q,f);OK(q.now.automatic==1&&!q.now.night&&!q.now.picture);
 OK(settings_save(&p,"/nowhere/x")==-1);
 srand(2);settings_load(&p,"/nowhere");OK(p.now.android==1);settings_open(&p,0);pic(v[1],"both",&p);settings_open(&p,2);settings_turn(&p,3);OK(p.row==4);settings_press(&p);settings_turn(&p,-1);OK(settings_press(&p)==SETTINGS_REDRAW&&p.now.android==0&&p.now.picture==0);pic(v[1],"android",&p);
 settings_turn(&p,9);OK(settings_press(&p)==SETTINGS_RECONNECT);OK(!settings_save(&p,f));settings_load(&q,f);OK(q.now.android==0);settings_open(&p,1);settings_turn(&p,9);OK(p.row==6);
 settings_open(&p,2);for(i=0;i<200000;i++){int r=rand()%4;if(r==0)settings_press(&p);else if(r==1)settings_back(&p);else settings_turn(&p,rand()%9-4);if(i%5000==0)settings_open(&p,rand()%3);OK(p.row>=0&&p.row<16&&(p.row!=12||maps)&&p.now.night>=0&&p.now.night<3&&p.now.picture>=0&&p.now.picture<3&&(p.now.automatic|1)==1);if(i%997==0)settings_render(&p,b);}
 /* 0.8.1: Android internet is a choice of its own, only offered for Android or no phone; both survive a save */
 {int ph,seen[3]={0};for(ph=0;ph<3;ph++){settings_load(&p,"/nowhere");settings_open(&p,ph);for(i=0;i<300;i++){int k=rand()%4;if(k)settings_turn(&p,1);else settings_press(&p);if(p.row==10)seen[ph]=1;if(p.row==9)OK(ph!=2);if(rand()%60==0)settings_open(&p,ph);}}OK(seen[0]&&!seen[1]&&seen[2]);}
 settings_load(&p,"/nowhere");OK(!p.now.net&&!p.now.android_net&&!p.now.maps);p.now.android_net=1;OK(!settings_save(&p,f));settings_load(&q,f);OK(q.now.android_net==1&&!q.now.net);
 /* wireless: off at first, offered for both phones and for none, survives a save */
 {int ph,seen[3]={0};for(ph=0;ph<3;ph++){settings_load(&p,"/nowhere");settings_open(&p,ph);for(i=0;i<300;i++){int k=rand()%4;if(k)settings_turn(&p,1);else settings_press(&p);if(p.row==11)seen[ph]=1;if(rand()%60==0)settings_open(&p,ph);}}OK(seen[0]&&seen[1]&&seen[2]);}
 settings_load(&p,"/nowhere");OK(!p.now.air);settings_open(&p,0);settings_turn(&p,9);settings_press(&p);while(p.row!=11)settings_turn(&p,1);pic(v[1],"more",&p);settings_press(&p);settings_turn(&p,1);OK(settings_press(&p)==SETTINGS_REDRAW&&p.now.air==1);OK(!settings_save(&p,f));settings_load(&q,f);OK(q.now.air==1&&!q.now.net);
 snprintf(q.status[0],64,"Version 0.9");snprintf(q.status[2],64,"Wireless: turn on Wi-Fi in the MMI's menu.");settings_open(&q,0);pic(v[1],"airnote",&q);
 /* updates: only without a phone, and only when the start script offers them */
 settings_load(&p,"/nowhere");settings_open(&p,0);settings_at_update(&p);OK(!p.extra);
 p.update=1;settings_open(&p,0);settings_turn(&p,9);settings_press(&p);settings_turn(&p,9);OK(p.extra&&settings_press(&p)==SETTINGS_UPDATE);pic(v[1],"update",&p);
 settings_turn(&p,-1);OK(settings_press(&p)==SETTINGS_REDRAW&&p.editing);settings_turn(&p,1);settings_press(&p);OK(p.now.online);pic(v[1],"online",&p);OK(!settings_save(&p,f));settings_load(&q,f);OK(q.now.online==1&&!q.now.net);
 p.update=2;strcpy(p.update_to,"0.9.7");strcpy(p.update_note[0],"From version 0.9.6 to version 0.9.7. Takes about a minute.");strcpy(p.update_note[1],"Only while parked. Your certificates and settings stay.");settings_open(&p,0);settings_at_update(&p);OK(settings_press(&p)==SETTINGS_UPDATE);pic(v[1],"install",&p);
 for(i=1;i<3;i++){int k;settings_open(&p,i);settings_at_update(&p);OK(!p.extra);for(k=0;k<3000;k++){int a=rand()%4==0?(int)settings_press(&p):(int)settings_turn(&p,rand()%9-4);OK(a!=SETTINGS_UPDATE);if(a==SETTINGS_BACK||a==SETTINGS_TO_MMI)settings_open(&p,i);}}
 printf(bad?"FAILED %d\n":"settings_page: all passed\n",bad);return bad!=0;
}
