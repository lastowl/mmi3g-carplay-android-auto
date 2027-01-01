/* SPDX-License-Identifier: GPL-3.0-or-later. See zlib.h here */
#include "zlib.h"
#include <dlfcn.h>
#include <string.h>
static void *of(const char *name){static void *lib;if(!lib&&!(lib=dlopen("/usr/lib/libz.so.2",RTLD_NOW)))lib=dlopen("libz.so.2",RTLD_NOW);return lib?dlsym(lib,name):NULL;}
int uncompress(unsigned char *t,uLongf *tn,const unsigned char *f,uLong fn){
 int (*call)(unsigned char *,uLongf *,const unsigned char *,uLong);void *s=of("uncompress");if(!s)return -6;memcpy(&call,&s,sizeof call);return call(t,tn,f,fn);}
int compress2(unsigned char *t,uLongf *tn,const unsigned char *f,uLong fn,int level){
 int (*call)(unsigned char *,uLongf *,const unsigned char *,uLong,int);void *s=of("compress2");if(!s)return -6;memcpy(&call,&s,sizeof call);return call(t,tn,f,fn,level);}
uLong compressBound(uLong n){return n+(n>>12)+(n>>14)+11;}
