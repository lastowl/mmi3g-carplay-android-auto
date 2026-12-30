/* SPDX-License-Identifier: GPL-3.0-or-later. On the car OpenSSL 1.1.1 is a file next to the program, opened when needed; elsewhere the normal headers. */
#ifndef MMI_AA_TLS_H
#define MMI_AA_TLS_H
#ifndef __QNXNTO__
#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#define aa_tls_load() 0
#else
#include <stddef.h>
typedef struct aa_ssl_ctx SSL_CTX;typedef struct aa_ssl SSL;typedef struct aa_bio BIO;
#define SSL_ERROR_WANT_READ 2
#define SSL_FILETYPE_PEM 1
#define SSL_VERIFY_NONE 0
#define TLS1_2_VERSION 0x0303
struct aa_tls_calls {
 const void *(*TLS_client_method)(void);
 SSL_CTX *(*SSL_CTX_new)(const void *);void (*SSL_CTX_free)(SSL_CTX *);long (*SSL_CTX_ctrl)(SSL_CTX *,int,long,void *);
 void (*SSL_CTX_set_security_level)(SSL_CTX *,int);void (*SSL_CTX_set_verify)(SSL_CTX *,int,void *);
 int (*SSL_CTX_set_cipher_list)(SSL_CTX *,const char *);
 int (*SSL_CTX_use_certificate_file)(SSL_CTX *,const char *,int);int (*SSL_CTX_use_PrivateKey_file)(SSL_CTX *,const char *,int);
 int (*SSL_CTX_check_private_key)(const SSL_CTX *);
 SSL *(*SSL_new)(SSL_CTX *);void (*SSL_free)(SSL *);void (*SSL_set_bio)(SSL *,BIO *,BIO *);void (*SSL_set_connect_state)(SSL *);
 int (*SSL_do_handshake)(SSL *);int (*SSL_get_error)(const SSL *,int);int (*SSL_read)(SSL *,void *,int);int (*SSL_write)(SSL *,const void *,int);
 const void *(*BIO_s_mem)(void);BIO *(*BIO_new)(const void *);int (*BIO_free)(BIO *);
 int (*BIO_read)(BIO *,void *,int);int (*BIO_write)(BIO *,const void *,int);long (*BIO_ctrl)(BIO *,int,long,void *);
};
extern struct aa_tls_calls aa_tls;
int aa_tls_load(void); /* MMI_TLS_LIBRARY: the file; 0 good */
#define TLS_client_method aa_tls.TLS_client_method
#define SSL_CTX_new aa_tls.SSL_CTX_new
#define SSL_CTX_free(c) do{if(c)aa_tls.SSL_CTX_free(c);}while(0)
#define SSL_CTX_set_min_proto_version(c,v) aa_tls.SSL_CTX_ctrl(c,123,v,NULL)
#define SSL_CTX_set_max_proto_version(c,v) aa_tls.SSL_CTX_ctrl(c,124,v,NULL)
#define SSL_CTX_set_security_level aa_tls.SSL_CTX_set_security_level
#define SSL_CTX_set_verify aa_tls.SSL_CTX_set_verify
#define SSL_CTX_set_cipher_list aa_tls.SSL_CTX_set_cipher_list
#define SSL_CTX_use_certificate_file aa_tls.SSL_CTX_use_certificate_file
#define SSL_CTX_use_PrivateKey_file aa_tls.SSL_CTX_use_PrivateKey_file
#define SSL_CTX_check_private_key aa_tls.SSL_CTX_check_private_key
#define SSL_new aa_tls.SSL_new
#define SSL_free(c) do{if(c)aa_tls.SSL_free(c);}while(0)
#define SSL_set_bio aa_tls.SSL_set_bio
#define SSL_set_connect_state aa_tls.SSL_set_connect_state
#define SSL_do_handshake aa_tls.SSL_do_handshake
#define SSL_get_error aa_tls.SSL_get_error
#define SSL_read aa_tls.SSL_read
#define SSL_write aa_tls.SSL_write
#define BIO_s_mem aa_tls.BIO_s_mem
#define BIO_new aa_tls.BIO_new
#define BIO_free(b) do{if(b)aa_tls.BIO_free(b);}while(0)
#define BIO_read aa_tls.BIO_read
#define BIO_write aa_tls.BIO_write
#define BIO_ctrl_pending(b) ((size_t)aa_tls.BIO_ctrl(b,10,0,NULL))
#define BIO_set_mem_eof_return(b,v) aa_tls.BIO_ctrl(b,130,v,NULL)
#endif
#endif
