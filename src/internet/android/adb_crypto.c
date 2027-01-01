/* SPDX-License-Identifier: GPL-3.0-or-later. See adb_crypto.h */
#include "adb_crypto.h"
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
struct adb_crypto adb_crypto;
int adb_crypto_load(void){
 static const char *const names[]={"BN_new","BN_free","BN_num_bits","BN_bn2bin","BN_CTX_new","BN_CTX_free","BN_set_bit","BN_div","BN_mod_inverse","BN_sub","BN_get_word","BN_set_word","BN_zero_ex","BN_GENCB_new","BN_GENCB_free","BN_GENCB_set","BN_GENCB_get_arg","RSA_new","RSA_free","RSA_get0_key","RSA_generate_key_ex","RSA_sign","PEM_read_RSAPrivateKey","PEM_write_RSAPrivateKey","EVP_EncodeBlock"};
 typedef char every_name_has_a_place[sizeof names/sizeof *names*sizeof(void *)==sizeof adb_crypto?1:-1];
 static int ready;const char *f=getenv("MMI_TLS_LIBRARY");void *l;unsigned i;(void)sizeof(every_name_has_a_place);if(ready)return 0;
 if(!f||!(l=dlopen(f,RTLD_NOW|RTLD_LOCAL)))return -1;
 for(i=0;i<sizeof names/sizeof *names;i++){void *p=dlsym(l,names[i]);if(!p){printf("android_internet=missing %s\n",names[i]);return -1;}memcpy((char *)&adb_crypto+i*sizeof p,&p,sizeof p);}
 ready=1;return 0;
}
