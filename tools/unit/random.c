/* random: /dev/random and /dev/urandom for an MMI that has none. Our own, in place of QNX's program of that name.
 * Noise: how long the same small piece of work takes, in processor cycles, while the rest of the MMI runs (interrupts, caches, memory).
 * All of it is mixed with BLAKE2b; the answers come from ChaCha20 under a key that is replaced after every read, so an old answer
 * cannot be worked out from a later state. Nothing is given out before the noise counted is at least START_BITS. Each round of 256 timings
 * is judged by its most common value and by its most common step from one timing to the next; an eighth of the lower figure is counted.
 * random --check N : no device; prints N raw time differences, to judge the noise. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/neutrino.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/procmgr.h>
#include "monocypher.h"
#define START_BITS 512
#define MOST_ROUNDS 600
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static uint8_t key[32]; static int bits,rounds,kinds_seen; static volatile uint8_t mem[65536]; static uint32_t at;
/* On SH, QNX keeps the count in the upper half of ClockCycles(); the lower half is always 0 */
static uint32_t now(void){uint64_t c=ClockCycles();return (uint32_t)(c>>32)+(uint32_t)c;}
static uint32_t work(void){struct timespec t;uint32_t a=now(),i;
 for(i=0;i<24;i++){at=at*1103515245u+12345u+(uint32_t)mem[at>>16];mem[at>>16]^=(uint8_t)(at>>7);}
 clock_gettime(CLOCK_REALTIME,&t);if((at&63)==0)SchedYield();
 return now()-a+((uint32_t)t.tv_nsec<<20);}
/* bits in 256 timings by the most common one: 256*log2(256/most), rounded down */
static int worth(const uint32_t *v,int n){int i,j,k,most=0,x=0;for(i=0;i<n;i++){for(k=0,j=0;j<n;j++)k+=v[j]==v[i];if(k>most)most=k;}
 for(k=most;k*2<=n;k*=2)x+=n;              /* whole powers of two */
 if(k*4<=n*3)x+=n*2/5;                     /* log2(4/3)=0.415 */
 return x;}
static void stir(void){uint32_t v[256],s[255];uint8_t n[32];crypto_blake2b_ctx c;int i,a,b,j,kinds=0;struct timespec t;
 for(i=0;i<256;i++)v[i]=work();
 clock_gettime(CLOCK_REALTIME,&t);
 pthread_mutex_lock(&lock);crypto_blake2b_init(&c,32);crypto_blake2b_update(&c,key,32);crypto_blake2b_update(&c,(uint8_t*)v,sizeof v);crypto_blake2b_update(&c,(uint8_t*)&t,sizeof t);crypto_blake2b_final(&c,n);
 memcpy(key,n,32);
 if(bits<START_BITS){for(i=0;i<256;i++)v[i]&=0xfffff;for(i=0;i<255;i++)s[i]=v[i+1]-v[i];a=worth(v,256);b=worth(s,255);bits+=(a<b?a:b)/8;rounds++;
  for(i=0;i<256;i++){for(j=0;j<i&&v[j]!=v[i];j++);kinds+=j==i;}if(kinds>kinds_seen)kinds_seen=kinds;}
 pthread_mutex_unlock(&lock);crypto_wipe(v,sizeof v);crypto_wipe(s,sizeof s);crypto_wipe(n,32);}
static void give(uint8_t *out,size_t n){uint8_t next[32],nonce[8]={0};
 pthread_mutex_lock(&lock);crypto_chacha20_djb(next,NULL,32,key,nonce,0);crypto_chacha20_djb(out,NULL,n,key,nonce,1);memcpy(key,next,32);pthread_mutex_unlock(&lock);crypto_wipe(next,32);}
static void *stirrer(void *u){(void)u;for(;;){stir();usleep(250000);}return NULL;}
static int rd(resmgr_context_t *c,io_read_t *m,RESMGR_OCB_T *o){uint8_t b[1024];int n,r=iofunc_read_verify(c,m,o,NULL);if(r!=EOK)return r;
 if((m->i.xtype&_IO_XTYPE_MASK)!=_IO_XTYPE_NONE)return ENOSYS;
 n=m->i.nbytes;if(n<0)return EINVAL;if(n>(int)sizeof b)n=sizeof b;if(!n){_IO_SET_READ_NBYTES(c,0);return _RESMGR_NPARTS(0);}
 stir();give(b,(size_t)n);MsgReply(c->rcvid,n,b,(size_t)n);crypto_wipe(b,sizeof b);return _RESMGR_NOREPLY;}
/* what others write is mixed in, but never counted */
static int wr(resmgr_context_t *c,io_write_t *m,RESMGR_OCB_T *o){uint8_t b[256],n[32];crypto_blake2b_ctx h;int k,r=iofunc_write_verify(c,m,o,NULL);if(r!=EOK)return r;
 if((m->i.xtype&_IO_XTYPE_MASK)!=_IO_XTYPE_NONE)return ENOSYS;
 k=m->i.nbytes<(int)sizeof b?m->i.nbytes:(int)sizeof b;if(k>0&&(k=resmgr_msgread(c,b,(size_t)k,sizeof m->i))<0)return errno;
 if(k>0){pthread_mutex_lock(&lock);crypto_blake2b_init(&h,32);crypto_blake2b_update(&h,key,32);crypto_blake2b_update(&h,b,(size_t)k);crypto_blake2b_final(&h,n);memcpy(key,n,32);pthread_mutex_unlock(&lock);}
 _IO_SET_WRITE_NBYTES(c,m->i.nbytes);return _RESMGR_NPARTS(0);}
int main(int n,char **v){static resmgr_connect_funcs_t cf;static resmgr_io_funcs_t io;static iofunc_attr_t a[2];static const char *const name[2]={"/dev/random","/dev/urandom"};
 dispatch_t *d;dispatch_context_t *x;resmgr_attr_t ra;pthread_t t;int i;
 if(n>2&&!strcmp(v[1],"--check")){for(i=atoi(v[2]);i>0;i--)printf("%lu\n",(unsigned long)(work()&0xfffff));return 0;}
 for(i=0;i<MOST_ROUNDS&&bits<START_BITS;i++)stir();
#ifdef DESK_ONLY   /* the emulator's clock has no noise: for tests of the device itself, never for a card */
 if(bits<START_BITS){puts("random=DESK_ONLY_NOT_RANDOM");bits=START_BITS;}
#endif
 printf("random=%s counted_bits=%d rounds=%d kinds=%d\n",bits<START_BITS?"no_noise":"ready",bits,rounds,kinds_seen);fflush(stdout);
 if(bits<START_BITS)return 3;
 if(!(d=dispatch_create()))return 4;
 memset(&ra,0,sizeof ra);ra.nparts_max=1;ra.msg_max_size=2048;iofunc_func_init(_RESMGR_CONNECT_NFUNCS,&cf,_RESMGR_IO_NFUNCS,&io);io.read=rd;io.write=wr;
 for(i=0;i<2;i++){iofunc_attr_init(&a[i],S_IFCHR|0666,NULL,NULL);if(resmgr_attach(d,&ra,name[i],_FTYPE_ANY,0,&cf,&io,&a[i])==-1){perror(name[i]);if(!i)return 5;}}
 if(pthread_create(&t,NULL,stirrer,NULL))return 6;
 if(!(x=dispatch_context_alloc(d)))return 7;
 for(;;){if(!(x=dispatch_block(x))){if(errno==EINTR)continue;return 8;}dispatch_handler(x);}}
