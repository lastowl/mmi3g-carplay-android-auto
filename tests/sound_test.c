#include "../src/port/aa/aa_sound.h"
#include <stdio.h>
#include <string.h>
static struct aa_sound a;static int bad;
#define OK(c) do{if(!(c)){bad++;printf("FAIL %d\n",__LINE__);}}while(0)
int main(void){static uint8_t b[400000];int16_t o[512];int i,n;
 for(i=0;i<256;i++){b[4*i]=(uint8_t)i;b[4*i+2]=(uint8_t)(255-i);}
 aa_sound_state(&a,0,1);aa_sound_put(&a,0,b,1020);OK(!aa_sound_take(&a,o,256));aa_sound_put(&a,0,b+1020,4);
 OK(aa_sound_take(&a,o,256)&&o[0]==0&&o[1]==255&&o[510]==255&&o[511]==0);OK(!aa_sound_take(&a,o,256));
 /* speech over music, both too loud together */
 for(i=0;i<1024;i+=2){b[i]=0xff;b[i+1]=0x7f;}
 aa_sound_put(&a,0,b,1024);aa_sound_state(&a,1,1);aa_sound_put(&a,1,b,172);OK(aa_sound_waiting(&a)==258);
 OK(aa_sound_take(&a,o,256)&&o[0]==32767&&o[511]==32767);
 aa_sound_state(&a,1,0);OK(aa_sound_take(&a,o,256)&&o[2]==32767&&o[4]==0); /* its last two frames, then silence */
 OK(!aa_sound_take(&a,o,256)&&!aa_sound_waiting(&a));
 b[0]=0;b[1]=0;b[2]=0x2c;b[3]=1;aa_sound_put(&a,2,b,4);n=aa_sound_take(&a,o,256);OK(n&&o[6]==100&&o[8]==200&&o[10]==300);
 aa_sound_put(&a,0,b,sizeof b);OK(aa_sound_waiting(&a)==AA_RING&&a.dropped==100000-AA_RING);aa_sound_trim(&a,100);OK(aa_sound_waiting(&a)==100);aa_sound_clear(&a);OK(!aa_sound_waiting(&a));
 printf(bad?"FAILED\n":"aa_sound: all passed\n");return bad;}
