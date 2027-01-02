/* SPDX-License-Identifier: GPL-3.0-only. On the computer only.
 * sign new KEYFILE            makes a signing key (32 secret bytes) and prints the public one
 * sign public KEYFILE         prints the public key
 * sign sign KEYFILE IN OUT    signs the file IN */
#include "monocypher.h"
#include "monocypher-ed25519.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int load(const char *f,uint8_t sk[64],uint8_t pk[32]){uint8_t seed[32];int d=open(f,O_RDONLY);ssize_t n=d<0?-1:read(d,seed,32);if(d>=0)close(d);if(n!=32)return -1;crypto_ed25519_key_pair(sk,pk,seed);return 0;} /* wipes seed */
int main(int c,char **v){
 uint8_t sk[64],pk[32],sig[64];int i;
 if(c==3&&!strcmp(v[1],"new")){uint8_t s[32];int r=open("/dev/urandom",O_RDONLY),d;if(r<0||read(r,s,32)!=32)return 1;close(r);d=open(v[2],O_WRONLY|O_CREAT|O_EXCL,0600);if(d<0||write(d,s,32)!=32||close(d)){perror(v[2]);return 1;}crypto_wipe(s,32);}
 if(c<3||load(v[2],sk,pk)){fputs("no key\n",stderr);return 1;}
 if(c==5&&!strcmp(v[1],"sign")){static uint8_t m[65536];FILE *f=fopen(v[3],"rb"),*o;size_t n;if(!f)return 1;n=fread(m,1,sizeof m,f);fclose(f);if(!n||n==sizeof m)return 1;crypto_ed25519_sign(sig,sk,m,n);crypto_wipe(sk,64);o=fopen(v[4],"wb");return !o||fwrite(sig,1,64,o)!=64||fclose(o);}
 crypto_wipe(sk,64);for(i=0;i<32;i++)printf("0x%02x%s",pk[i],i<31?",":"\n");return 0;
}
