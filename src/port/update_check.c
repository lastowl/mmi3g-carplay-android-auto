/* SPDX-License-Identifier: GPL-3.0-only. See update_check.h */
#include "update_check.h"
#include "monocypher-ed25519.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define MOST_FILES 400
#define MOST_SIZE (64ul*1024*1024)
/* plain names below carplay/, and run.sh: nothing else of the MMI can be named here */
static int name_ok(const char *s){
 const char *p;if(!strcmp(s,"run.sh"))return 1;
 if(strncmp(s,"carplay/",8)||strlen(s)>120)return 0;
 for(p=s;*p;p++){
  if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='.'||*p=='_'||*p=='-'||*p=='/'))return 0;
  if(*p=='/'&&(p[1]=='/'||p[1]=='.'||!p[1]))return 0;}
 return 1;
}
static int version_ok(const char *s){size_t i,n=strlen(s);if(!n||n>20)return 0;for(i=0;i<n;i++)if(!((s[i]>='0'&&s[i]<='9')||(s[i]=='.'&&i&&i+1<n)))return 0;return 1;}
static int hex(const char *s,unsigned char *o){int i;for(i=0;i<128;i++){char c=s[i];int v=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;if(v<0)return -1;if(i&1)o[i/2]|=v;else o[i/2]=v<<4;}return 0;}
struct entry {unsigned char want[64];unsigned long size;const char *name;};
struct update {FILE *f;unsigned char *list;unsigned long list_end,whole;struct entry e[MOST_FILES];int files;};
static void done(struct update *u){if(u){if(u->f)fclose(u->f);free(u->list);free(u);}}
static struct update *begin(const char *file,const unsigned char key[32],char version[24],const char **why,int partly){
 unsigned char h[UPDATE_HEAD];unsigned long n,all=0;int i,k,need=0;char *l,*e;struct update *u=calloc(1,sizeof *u);long end;
 version[0]=0;*why="memory";if(!u)return NULL;
 *why="no_file";if(!(u->f=fopen(file,"rb")))goto bad;
 *why="not_an_update";if(fread(h,1,UPDATE_HEAD,u->f)!=UPDATE_HEAD||memcmp(h,"MMIUPD1\n",8))goto bad;
 n=(unsigned long)h[8]<<24|(unsigned long)h[9]<<16|(unsigned long)h[10]<<8|h[11];if(!n||n>UPDATE_LIST)goto bad;
 *why="memory";if(!(u->list=malloc(n+1)))goto bad;
 *why="not_complete";if(fread(u->list,1,n,u->f)!=n)goto bad;
 *why="signature";if(crypto_ed25519_check(h+12,key,u->list,n))goto bad;
 /* from here on the list is ours; it is still read with care */
 *why="list";if(memchr(u->list,0,n)||u->list[n-1]!='\n')goto bad;
 u->list[n]=0;
 for(i=0,l=(char*)u->list;*l;l=e+1,i++){
  struct entry *x=&u->e[u->files];int used=0;
  e=strchr(l,'\n');*e=0;
  if(i==0){if(strcmp(l,"mmi3g-carplay-android-auto update"))goto bad;continue;}
  if(i==1){if(strncmp(l,"version ",8)||!version_ok(l+8))goto bad;strcpy(version,l+8);continue;}
  if(u->files>=MOST_FILES||strlen(l)<131||hex(l,x->want)||l[128]!=' '||l[129]<'0'||l[129]>'9'||sscanf(l+129,"%lu %n",&x->size,&used)!=1||!used||x->size>MOST_SIZE)goto bad;
  x->name=l+129+used;if(!name_ok(x->name))goto bad;
  for(k=0;k<u->files;k++)if(!strcmp(u->e[k].name,x->name))goto bad;
  if(!strcmp(x->name,"carplay/mmi-carplay-live")||!strcmp(x->name,"carplay/carplay.sh")||!strcmp(x->name,"carplay/version.txt")||!strcmp(x->name,"run.sh"))need++;
  all+=x->size;if(all>MOST_SIZE)goto bad;
  u->files++;}
 if(need!=4)goto bad;
 /* a copy that was cut short is noticed at once, before anything is unpacked */
 u->list_end=UPDATE_HEAD+n;u->whole=u->list_end+all;if(partly){*why="ok";return u;}
 *why="not_complete";if(fseek(u->f,0,SEEK_END)||(end=ftell(u->f))<0||(unsigned long)end!=UPDATE_HEAD+n+all||fseek(u->f,(long)(UPDATE_HEAD+n),SEEK_SET))goto bad;
 *why="ok";return u;
bad:
 version[0]=0;done(u);return NULL;
}
int update_info(const char *file,const unsigned char key[32],char version[24],const char **why){struct update *u=begin(file,key,version,why,0);done(u);return u?0:-1;}
int update_start(const char *file,const unsigned char key[32],char version[24],unsigned long *list_end,unsigned long *whole,const char **why){struct update *u=begin(file,key,version,why,1);if(!u)return -1;*list_end=u->list_end;*whole=u->whole;done(u);return 0;}
static int one(struct update *u,const struct entry *x,const char *folder,const char **why){
 static unsigned char b[32768];unsigned char h[64];char path[400],*p;crypto_sha512_ctx c;unsigned long left=x->size;FILE *o=NULL;int bad=0;
 if(folder){
 snprintf(path,sizeof path,"%s/%s",folder,x->name);
 for(p=path+strlen(folder)+1;(p=strchr(p,'/'));p++){struct stat s;*p=0;if(stat(path,&s)&&mkdir(path,0700)){*why="not_written";return -1;}*p='/';}
 if(!(o=fopen(path,"wb"))){*why="not_written";return -1;}}
 crypto_sha512_init(&c);
 while(left&&!bad){size_t n=left<sizeof b?(size_t)left:sizeof b;if(fread(b,1,n,u->f)!=n){*why="not_read";bad=1;break;}crypto_sha512_update(&c,b,n);if(o&&fwrite(b,1,n,o)!=n){*why="not_written";bad=1;}left-=(unsigned long)n;}
 crypto_sha512_final(&c,h);if(o&&fclose(o)&&!bad){*why="not_written";bad=1;}
 if(!bad&&memcmp(h,x->want,64)){*why="damaged";bad=1;}
 if(!bad&&o&&chmod(path,0700)){*why="not_written";bad=1;} /* as on a card, where every file may be run */
 return bad?-1:0;
}
int update_unpack(const char *file,const unsigned char key[32],const char *folder,char version[24],const char **why){
 struct update *u;int i,rc=0;char path[400],v[32]="";FILE *f;
 if(folder&&strlen(folder)>200){*why="folder";return -1;}
 if(!(u=begin(file,key,version,why,0)))return -1;
 for(i=0;i<u->files&&!rc;i++)rc=one(u,&u->e[i],folder,why);
 /* the version the installer writes down must be the signed one */
 if(!rc&&folder){snprintf(path,sizeof path,"%s/carplay/version.txt",folder);f=fopen(path,"r");if(!f||!fgets(v,sizeof v,f))v[0]=0;if(f)fclose(f);v[strcspn(v,"\r\n")]=0;if(strcmp(v,version)){*why="version";rc=-1;}}
 if(rc)version[0]=0;
 done(u);return rc;
}
int update_whole(const char *file,const unsigned char key[32],char version[24],const char **why){return update_unpack(file,key,NULL,version,why);}
int update_newer(const char *a,const char *b){
 for(;;){unsigned long x=strtoul(a,(char**)&a,10),y=strtoul(b,(char**)&b,10);if(x!=y)return x>y;if(*a!='.'&&*b!='.')return 0;if(*a=='.')a++;if(*b=='.')b++;if(!*a&&!*b)return 0;}
}
