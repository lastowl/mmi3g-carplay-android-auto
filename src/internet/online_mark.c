/* SPDX-License-Identifier: GPL-3.0-or-later. See online_mark.h */
#include "online_mark.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
void online_mark(int online,uint64_t now){
 static int is,number;static uint64_t at;
 const char *f=getenv("MMI_ONLINE_FILE");FILE *h;
 if(!f||!*f)return;
 if(!online){if(is){is=0;unlink(f);}return;}
 if(is&&now>=at&&now-at<4000u)return;
 if(!(h=fopen(f,"w")))return;
 fprintf(h,"%d\n",++number);
 if(!fclose(h)){is=1;at=now;}
}
