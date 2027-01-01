/* 64-bit atomics for a processor without them: one short lock. Only OpenSSL's counters use these, never a signal handler */
#include <pthread.h>
#include <stdint.h>
static pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
#define HID __attribute__((visibility("hidden")))
uint64_t f_load(const volatile void *p,int o) __asm__("__atomic_load_8") HID;uint64_t f_load(const volatile void *p,int o){uint64_t v;(void)o;pthread_mutex_lock(&m);v=*(const volatile uint64_t*)p;pthread_mutex_unlock(&m);return v;}
void f_store(volatile void *p,uint64_t v,int o) __asm__("__atomic_store_8") HID;void f_store(volatile void *p,uint64_t v,int o){(void)o;pthread_mutex_lock(&m);*(volatile uint64_t*)p=v;pthread_mutex_unlock(&m);}
#define OP(n,s,e) uint64_t n(volatile void *p,uint64_t v,int o) __asm__(s) HID;uint64_t n(volatile void *p,uint64_t v,int o){uint64_t b;(void)o;pthread_mutex_lock(&m);b=*(volatile uint64_t*)p;*(volatile uint64_t*)p=e;pthread_mutex_unlock(&m);return b;}
OP(f_add,"__atomic_fetch_add_8",b+v) OP(f_sub,"__atomic_fetch_sub_8",b-v) OP(f_or,"__atomic_fetch_or_8",b|v) OP(f_and,"__atomic_fetch_and_8",b&v)
int f_free(unsigned long n,const volatile void *p) __asm__("__atomic_is_lock_free") HID;int f_free(unsigned long n,const volatile void *p){(void)p;return n<=4;}
