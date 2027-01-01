/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "earth_root.h"
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#define KEY 1016u
#define HEAD (8u+KEY)
#define TEXT_MAX (1024u*1024u)
static const uint8_t magic[6]={0x94,0x64,0x87,0x4e,0x66,0x00};
/* The published Google Earth Enterprise coding: XOR, 8 bytes at a time, 24 apart in the key. Its own inverse. */
static void code(uint8_t *d,size_t n,const uint8_t *key)
{
 size_t p=0,off=8,k=0;unsigned i;
 while(p+8<=n){
  off=(off+8)%24;
  for(k=off;p+8<=n&&k<KEY;p+=8,k+=24)for(i=0;i<8;i++)d[p+i]^=key[k+i];
 }
 if(p<n){while(k>=KEY){off=(off+8)%24;k=off;}while(p<n)d[p++]^=key[k++];}
}
static uint32_t get32(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t *p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
int earth_root_version(const uint8_t *b,size_t n){return n<HEAD+9||memcmp(b,magic,6)?-1:(int)((b[6]|(unsigned)b[7]<<8)^0x4200u);}
int earth_root_text(const uint8_t *in,size_t n,uint8_t **text,size_t *text_n)
{
 uint8_t *c,*t=NULL;uint32_t size;uLongf got;int rc=-1;
 *text=NULL;*text_n=0;
 if(earth_root_version(in,n)<0||n>TEXT_MAX||!(c=malloc(n-HEAD)))return -1;
 memcpy(c,in+HEAD,n-HEAD);code(c,n-HEAD,in+8);size=get32(c+4);
 if(get32(c)==0x7468deadu&&size&&size<=TEXT_MAX&&(t=malloc(size))){
  got=size;if(uncompress(t,&got,c+8,(uLong)(n-HEAD-8))==Z_OK&&got==size)rc=0;
 }
 free(c);if(rc){free(t);return -1;}
 *text=t;*text_n=size;return 0;
}
static size_t find(const uint8_t *t,size_t n,size_t from,const char *s)
{
 size_t l=strlen(s);for(;from+l<=n;from++)if(t[from]==(uint8_t)s[0]&&!memcmp(t+from,s,l))return from;
 return n;
}
int earth_root_names(const uint8_t *in,size_t n,const char *host,uint8_t **out,size_t *out_n)
{
 static const char *const name[3]={"[geoServer.host] \"","[ypServer.host] \"","[authServer.host] \""};
 size_t hl=strlen(host),tn,at,end,i;uint8_t *t,*b,*o;uLongf packed;
 *out=NULL;*out_n=0;
 if(!hl||hl>63||strspn(host,"abcdefghijklmnopqrstuvwxyz0123456789.-")!=hl||earth_root_text(in,n,&t,&tn))return -1;
 for(i=0;i<3;i++){
  at=find(t,tn,0,name[i]);if(at==tn||find(t,tn,at+1,name[i])!=tn)goto bad;
  at+=strlen(name[i]);for(end=at;end<tn&&t[end]!='"'&&t[end]!='\n';end++);
  if(end==tn||t[end]!='"'||!(b=malloc(tn-(end-at)+hl)))goto bad;
  memcpy(b,t,at);memcpy(b+at,host,hl);memcpy(b+at+hl,t+end,tn-end);tn=tn-(end-at)+hl;free(t);t=b;
 }
 packed=compressBound((uLong)tn);if(!(o=malloc(HEAD+8+packed)))goto bad;
 if(compress2(o+HEAD+8,&packed,t,(uLong)tn,9)!=Z_OK){free(o);goto bad;}
 memcpy(o,in,HEAD);put32(o+HEAD,0x7468deadu);put32(o+HEAD+4,(uint32_t)tn);code(o+HEAD,8+packed,in+8);
 free(t);*out=o;*out_n=HEAD+8+packed;return 0;
bad:free(t);return -1;
}
