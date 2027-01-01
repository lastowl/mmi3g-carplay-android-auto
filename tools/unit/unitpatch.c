/* unitpatch OUT: on the MMI, makes the two changed Bluetooth files for wireless from the unit's own. The unit's files are only read.
 * The same changes as tools/bluetooth/patch.py, which explains them. Refuses any other firmware than K0942_4. 0 = both written and checked. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned long cks(const unsigned char *b,size_t n){unsigned long c=0;size_t i,l=n;int k;
#define B(x) do{c^=(unsigned long)(x)<<24;for(k=0;k<8;k++)c=c&0x80000000UL?(c<<1^0x04C11DB7UL)&0xffffffffUL:c<<1&0xffffffffUL;}while(0)
 for(i=0;i<n;i++)B(b[i]);for(;l;l>>=8)B(l&255);return ~c&0xffffffffUL;}
static unsigned char *get(const char *p,size_t want,size_t room){FILE *f=fopen(p,"rb");unsigned char *b=malloc(want+room+1);size_t n;if(!f||!b){if(f)fclose(f);return NULL;}n=fread(b,1,want+1,f);fclose(f);if(n!=want){free(b);return NULL;}b[n]=0;return b;}
static int put(const char *d,const char *n,const unsigned char *b,size_t l){char p[300];FILE *f;int r;snprintf(p,sizeof p,"%s/%s",d,n);if(!(f=fopen(p,"wb")))return -1;r=fwrite(b,1,l,f)==l;r=!fclose(f)&&r;if(!r)remove(p);return r?0:-1;}
#define PHONE "\0\0\0\0\xde\xca\xfa\xde\xde\xca\xde\xaf\xde\xca\xca\xfe"
#define CAR   "\0\0\0\0\xde\xca\xfa\xde\xde\xca\xde\xaf\xde\xca\xca\xff"
#define DROID "\x4d\xe1\x7a\x00\x52\xcb\x11\xe6\xbd\xf4\x08\x00\x20\x0c\x9a\x66"
#define OLD   "\x14\x3d\xd5\xd0\x9c\x48\x11\xe0\x90\x57\x9c\xdf\x03\x41\x48\x41"
#define LIST  "\x35\x22\x1c" CAR "\x1c" DROID
static const struct {unsigned long at;int n;const char *old,*neu;} C[]={
 {0x11B6E0,16,OLD,PHONE},{0x153E8B,16,OLD,PHONE},{0x153EBF,16,OLD,CAR},{0x154AFF,16,OLD,PHONE},
 {0x80DF8,4,"\x86\x2f\x19\xc7","\x0b\x00\x00\xe0"},{0x80BF0,4,"\x86\x2f\x32\xc7","\x0b\x00\x00\xe0"},{0x80EC8,2,"\x05\xe0","\x00\xe0"},
 {0x15EB64,4,"\x01\x00\x13\x00","\x01\x00\x24\x00"},{0xAB18,8,"\xa5\x00\x00\x00\xbc\x3e\x15\x00","\xa5\x00\x00\x00\xfc\x0d\x08\x00"}};
static const char *const S[][2]={{"MonitorService.LogMode = 3","MonitorService.LogMode = 2"},
 {"MonitorService.LogFileName = /hbsystem/multicore/temic/0","MonitorService.LogFileName = /fs/tmpfs/psslog"},
 {"SPPCRD_TERM,A2DP_SOURCE,A2DP,AVRCP","SPPCRD_TERM,A2DP_SOURCE,A2DP,AVRCP,AHA"}};
int main(int c,char **v){const char *root=c>2?v[2]:"";char p[300];unsigned char *b,*t;size_t n=35176,i;
 if(c<2){fputs("unitpatch OUT\n",stderr);return 2;}
 snprintf(p,sizeof p,"%s/usr/lib/libbssservice.so",root);b=get(p,1447656,0);if(!b||cks(b,1447656)!=2508341686UL){puts("unitpatch=other_library");return 3;}
 snprintf(p,sizeof p,"%s/usr/data/pss.cfg",root);t=get(p,n,400);if(!t||cks(t,n)!=3333261186UL){puts("unitpatch=other_settings");return 4;}
 for(i=0;i<sizeof C/sizeof *C;i++){if(memcmp(b+C[i].at,C[i].old,(size_t)C[i].n)){puts("unitpatch=unexpected");return 5;}memcpy(b+C[i].at,C[i].neu,(size_t)C[i].n);}
 memcpy(b+0x80DFC,LIST,36);
 for(i=0;i<3;i++){char *q=strstr((char*)t,S[i][0]);size_t o=strlen(S[i][0]),w=strlen(S[i][1]);if(!q||strstr(q+1,S[i][0])){puts("unitpatch=unexpected");return 5;}memmove(q+w,q+o,strlen(q+o)+1);memcpy(q,S[i][1],w);n=n-o+w;}
 n+=(size_t)snprintf((char*)t+n,300,"\nBtCtrl_SPP0.InstName = Serial\nBtCtrl_SPP0.IfName = /dev/spp\nBtCtrl_SPP0.IfUnit = 0\nBtCtrl_SPP1.InstName = CarPlay\nBtCtrl_SPP1.IfName = /dev/spp\nBtCtrl_SPP1.IfUnit = 1\n");
 if(cks(b,1447656)!=2455809370UL||n!=35337||cks(t,n)!=4061018012UL){puts("unitpatch=result_differs");return 6;}
 if(put(v[1],"libbssservice.so",b,1447656)||put(v[1],"pss.cfg",t,n)){puts("unitpatch=write_failed");return 7;}
 puts("unitpatch=ok");return 0;}
