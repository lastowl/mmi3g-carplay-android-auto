/* SPDX-License-Identifier: GPL-3.0-or-later
 * The few OpenSSL 1.1.1 functions adb_key.c needs, taken at run time from the library that is on the card already (MMI_TLS_LIBRARY). */
#ifndef ADB_CRYPTO_H
#define ADB_CRYPTO_H
#include <stdio.h>
typedef struct bn BIGNUM;typedef struct bn_ctx BN_CTX;typedef struct bn_gencb BN_GENCB;typedef struct rsa RSA;
#define NID_sha1 64
struct adb_crypto {
 BIGNUM *(*BN_new_)(void);
 void (*BN_free_)(BIGNUM *);
 int (*BN_num_bits_)(const BIGNUM *);
 int (*BN_bn2bin_)(const BIGNUM *,unsigned char *);
 BN_CTX *(*BN_CTX_new_)(void);
 void (*BN_CTX_free_)(BN_CTX *);
 int (*BN_set_bit_)(BIGNUM *,int);
 int (*BN_div_)(BIGNUM *,BIGNUM *,const BIGNUM *,const BIGNUM *,BN_CTX *);
 BIGNUM *(*BN_mod_inverse_)(BIGNUM *,const BIGNUM *,const BIGNUM *,BN_CTX *);
 int (*BN_sub_)(BIGNUM *,const BIGNUM *,const BIGNUM *);
 unsigned long (*BN_get_word_)(const BIGNUM *);
 int (*BN_set_word_)(BIGNUM *,unsigned long);
 void (*BN_zero_ex_)(BIGNUM *);
 BN_GENCB *(*BN_GENCB_new_)(void);
 void (*BN_GENCB_free_)(BN_GENCB *);
 void (*BN_GENCB_set_)(BN_GENCB *,int (*)(int,int,BN_GENCB *),void *);
 void *(*BN_GENCB_get_arg_)(BN_GENCB *);
 RSA *(*RSA_new_)(void);
 void (*RSA_free_)(RSA *);
 void (*RSA_get0_key_)(const RSA *,const BIGNUM **,const BIGNUM **,const BIGNUM **);
 int (*RSA_generate_key_ex_)(RSA *,int,BIGNUM *,BN_GENCB *);
 int (*RSA_sign_)(int,const unsigned char *,unsigned,unsigned char *,unsigned *,RSA *);
 RSA *(*PEM_read_RSAPrivateKey_)(FILE *,RSA **,void *,void *);
 int (*PEM_write_RSAPrivateKey_)(FILE *,RSA *,const void *,unsigned char *,int,void *,void *);
 int (*EVP_EncodeBlock_)(unsigned char *,const unsigned char *,int);
};
extern struct adb_crypto adb_crypto;int adb_crypto_load(void); /* 0 = ready */
#define BN_new adb_crypto.BN_new_
#define BN_free adb_crypto.BN_free_
#define BN_num_bits adb_crypto.BN_num_bits_
#define BN_bn2bin adb_crypto.BN_bn2bin_
#define BN_CTX_new adb_crypto.BN_CTX_new_
#define BN_CTX_free adb_crypto.BN_CTX_free_
#define BN_set_bit adb_crypto.BN_set_bit_
#define BN_div adb_crypto.BN_div_
#define BN_mod_inverse adb_crypto.BN_mod_inverse_
#define BN_sub adb_crypto.BN_sub_
#define BN_get_word adb_crypto.BN_get_word_
#define BN_set_word adb_crypto.BN_set_word_
#define BN_zero_ex adb_crypto.BN_zero_ex_
#define BN_GENCB_new adb_crypto.BN_GENCB_new_
#define BN_GENCB_free adb_crypto.BN_GENCB_free_
#define BN_GENCB_set adb_crypto.BN_GENCB_set_
#define BN_GENCB_get_arg adb_crypto.BN_GENCB_get_arg_
#define RSA_new adb_crypto.RSA_new_
#define RSA_free adb_crypto.RSA_free_
#define RSA_get0_key adb_crypto.RSA_get0_key_
#define RSA_generate_key_ex adb_crypto.RSA_generate_key_ex_
#define RSA_sign adb_crypto.RSA_sign_
#define PEM_read_RSAPrivateKey adb_crypto.PEM_read_RSAPrivateKey_
#define PEM_write_RSAPrivateKey adb_crypto.PEM_write_RSAPrivateKey_
#define EVP_EncodeBlock adb_crypto.EVP_EncodeBlock_
#define BN_mod(r,a,m,c) BN_div(NULL,r,a,m,c)
#define BN_zero(a) BN_zero_ex(a)
#define BN_num_bytes(a) ((BN_num_bits(a)+7)/8)
#endif
