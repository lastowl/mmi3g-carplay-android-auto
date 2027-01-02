/* update_test INFO|UNPACK FILE FOLDER KEYHEX : prints what update_check says. update_test newer: the version rule */
#include "update_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int c,char **v){unsigned char k[32];char ver[24];const char *why="?";int i,rc;unsigned x;
 if(c==2){static const struct{const char *a,*b;int n;}t[]={{"0.9.7","0.9.6",1},{"0.9.6","0.9.6",0},{"0.9.6","0.9.7",0},{"0.9.10","0.9.9",1},{"1.0","0.9.9",1},{"0.9","0.9.1",0},{"0.9.1","0.9",1},{"1","1.0",0},{"0.10","0.9.9",1}};
  for(i=rc=0;i<9;i++)if(update_newer(t[i].a,t[i].b)!=t[i].n){printf("FAIL %s %s\n",t[i].a,t[i].b);rc=1;}return rc;}
 for(i=0;i<32;i++){sscanf(v[4]+2*i,"%2x",&x);k[i]=x;}
 rc=v[1][0]=='I'?update_info(v[2],k,ver,&why):update_unpack(v[2],k,v[3],ver,&why);printf("%d %s %s\n",rc,why,ver);return 0;}
