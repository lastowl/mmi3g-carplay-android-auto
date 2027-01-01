/* SPDX-License-Identifier: GPL-3.0-or-later. See adb_key.h */
#define OPENSSL_SUPPRESS_DEPRECATED
#include "adb_key.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef ADB_CRYPTO_AT_RUN_TIME
#include "adb_crypto.h"
#else
#include <openssl/bn.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#define adb_crypto_load() 0
#endif
struct adb_key {RSA *r;char text[800];};
static void word(uint8_t *b,uint32_t v){b[0]=(uint8_t)v;b[1]=(uint8_t)(v>>8);b[2]=(uint8_t)(v>>16);b[3]=(uint8_t)(v>>24);}
static int little(const BIGNUM *n,uint8_t *b){uint8_t t[256];int i;if(BN_num_bytes(n)>256)return -1;memset(t,0,256);BN_bn2bin(n,t+256-BN_num_bytes(n));for(i=0;i<256;i++)b[i]=t[255-i];return 0;}
/* Android's own layout: words, -1/n mod 2^32, n, R^2 mod n, e */
static int describe(struct adb_key *k){
 uint8_t b[524];const BIGNUM *n,*e;BN_CTX *c=BN_CTX_new();BIGNUM *x=BN_new(),*m=BN_new(),*i=BN_new();int bad=1;
 RSA_get0_key(k->r,&n,&e,NULL);
 if(c&&x&&m&&i&&BN_num_bits(n)==2048&&BN_set_bit(m,32)&&BN_mod(x,n,m,c)&&BN_mod_inverse(i,x,m,c)&&BN_sub(i,m,i)){
  word(b,64);word(b+4,(uint32_t)BN_get_word(i));word(b+520,(uint32_t)BN_get_word(e));BN_zero(x);
  if(!little(n,b+8)&&BN_set_bit(x,4096)&&BN_mod(x,x,n,c)&&!little(x,b+264)){EVP_EncodeBlock((unsigned char *)k->text,b,524);strcat(k->text," mmi@car");bad=0;}}
 BN_free(x);BN_free(m);BN_free(i);BN_CTX_free(c);return bad;
}
static int go_on(int a,int b,BN_GENCB *c){const volatile int *s=BN_GENCB_get_arg(c);(void)a;(void)b;return !(s&&*s);}
struct adb_key *adb_key_load(const char *file,const volatile int *stop){
 struct adb_key *k=calloc(1,sizeof *k);FILE *f;int fd;BIGNUM *e;BN_GENCB *cb;if(!k)return NULL;
 if(adb_crypto_load()){free(k);return NULL;}
 if((f=fopen(file,"r"))){k->r=PEM_read_RSAPrivateKey(f,NULL,NULL,NULL);fclose(f);}
 if(!k->r){ /* missing or unreadable: a new one; the phone asks again */
  k->r=RSA_new();e=BN_new();cb=BN_GENCB_new();if(cb)BN_GENCB_set(cb,go_on,(void *)(uintptr_t)stop);
  if(!k->r||!e||!cb||!BN_set_word(e,65537)||!RSA_generate_key_ex(k->r,2048,e,cb)){BN_free(e);BN_GENCB_free(cb);adb_key_free(k);return NULL;}
  BN_free(e);BN_GENCB_free(cb);unlink(file);
  if((fd=open(file,O_WRONLY|O_CREAT|O_EXCL,0600))>=0){if((f=fdopen(fd,"w"))){PEM_write_RSAPrivateKey(f,k->r,NULL,NULL,0,NULL,NULL);if(fclose(f))unlink(file);}else close(fd);}}
 if(describe(k)){adb_key_free(k);return NULL;}
 return k;
}
int adb_key_make(const char *file){
 char t[300];struct adb_key *k;int r;if(!access(file,R_OK))return 0;if(snprintf(t,sizeof t,"%s.new",file)>=(int)sizeof t)return -1;
 unlink(t);if(!(k=adb_key_load(t,NULL)))return -1;adb_key_free(k);
 r=rename(t,file);if(r)unlink(t);return r?-1:0;
}
int adb_key_sign(void *v,const uint8_t token[20],uint8_t out[256]){unsigned n=0;return !(RSA_sign(NID_sha1,token,20,out,&n,((struct adb_key *)v)->r)&&n==256);}
const char *adb_key_public(const struct adb_key *k){return k->text;}
void adb_key_free(struct adb_key *k){if(k){RSA_free(k->r);free(k);}}
