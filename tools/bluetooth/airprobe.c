/* airprobe INTERFACE [SECONDS]: opens the lowest layer, asks every IPv6 device on the link to answer (ping to ff02::1) and counts. No addresses are printed. */
#include "air.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
static unsigned answers,neighbour;
static void frame(void *v,const unsigned char *p,size_t n){(void)v;if(n>=62&&p[20]==58){if(p[54]==129)answers++;else if(p[54]>=133&&p[54]<=136)neighbour++;}}
int main(int c,char **v){unsigned char m[6],f[70];const char *w;struct mmi_air *a;int i,s=c>2?atoi(v[2]):4,rc=0;uint32_t sum=0;setvbuf(stdout,NULL,_IOLBF,0);
 if(c<2)return 64;a=mmi_air_open(v[1],m,&w);if(!a){printf("air=failed at=%s errno=%d\n",w,errno);return 1;}
 printf("air=open filter=%s\n",mmi_air_filter(a));
 memset(f,0,70);f[0]=f[1]=0x33;f[5]=1;memcpy(f+6,m,6);f[12]=0x86;f[13]=0xdd;f[14]=0x60;f[19]=16;f[20]=58;f[21]=255;
 f[22]=0xfe;f[23]=0x80;memcpy(f+30,m,3);f[30]^=2;f[33]=0xff;f[34]=0xfe;memcpy(f+35,m+3,3);f[38]=0xff;f[39]=2;f[53]=1;f[54]=128;f[58]=0x4d;f[59]=0x4d;f[61]=1;
 for(i=22;i<70;i+=2)sum+=(uint32_t)f[i]<<8|f[i+1];sum+=16+58;while(sum>>16)sum=(sum&0xffff)+(sum>>16);sum=~sum;f[56]=(unsigned char)(sum>>8);f[57]=(unsigned char)sum;
 for(i=0;i<s*20;i++){if(i%20==0)rc=mmi_air_send(a,f,70);if(rc<0||mmi_air_read(a,frame,NULL)<0){printf("air=broken rc=%d errno=%d\n",rc,errno);return 2;}usleep(50000);}
 {const struct mmi_air_counts *n=mmi_air_counts(a);printf("sent=%lu received=%lu ping_answers=%u neighbour_messages=%u cut=%lu damaged=%lu foreign=%lu\n",n->out,n->in,answers,neighbour,n->cut,n->damaged,n->other);}
 mmi_air_close(a);return 0;}
