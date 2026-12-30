/* SPDX-License-Identifier: GPL-3.0-or-later. See aa_tls.h */
#include "aa_tls.h"
#ifdef __QNXNTO__
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct aa_tls_calls aa_tls;
int aa_tls_load(void){
 static int ready;static const char *const names[]={"TLS_client_method","SSL_CTX_new","SSL_CTX_free","SSL_CTX_ctrl","SSL_CTX_set_security_level","SSL_CTX_set_verify",
  "SSL_CTX_set_cipher_list","SSL_CTX_use_certificate_file","SSL_CTX_use_PrivateKey_file","SSL_CTX_check_private_key","SSL_new","SSL_free","SSL_set_bio","SSL_set_connect_state",
  "SSL_do_handshake","SSL_get_error","SSL_read","SSL_write","BIO_s_mem","BIO_new","BIO_free","BIO_read","BIO_write","BIO_ctrl"};
 typedef char every_name_has_a_place[sizeof names/sizeof *names*sizeof(void *)==sizeof aa_tls?1:-1];
 const char *file=getenv("MMI_TLS_LIBRARY");void *lib;unsigned i;(void)sizeof(every_name_has_a_place);
 if(ready)return 0;
 if(!file||!(lib=dlopen(file,RTLD_NOW|RTLD_LOCAL))){printf("android_tls=no_library\n");return -1;}
 for(i=0;i<sizeof names/sizeof *names;i++){void *p=dlsym(lib,names[i]);if(!p){printf("android_tls=missing %s\n",names[i]);return -1;}memcpy((char *)&aa_tls+i*sizeof p,&p,sizeof p);}
 ready=1;return 0;
}
#else
typedef int aa_tls_uses_the_normal_headers;
#endif
