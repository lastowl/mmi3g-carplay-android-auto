/* update_fetch_test PORT FOLDER NOW KEYHEX */
#include "update_fetch.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
int main(int c,char **v){unsigned char k[32];unsigned x;int i,r;(void)c;signal(SIGPIPE,SIG_IGN);for(i=0;i<32;i++){sscanf(v[4]+2*i,"%2x",&x);k[i]=x;}r=update_fetch(atoi(v[1]),v[2],v[3],k);printf("got=%d\n",r);return 0;}
