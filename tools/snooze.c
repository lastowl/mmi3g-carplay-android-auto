/* SPDX-License-Identifier: GPL-3.0-only
 * snooze MS          waits that long (1 to 2000 ms); the MMI's own sleep knows whole seconds only
 * snooze MS FILE     the same, but ends as soon as FILE is there and not empty (looks every 20 ms): 0 there, 1 not */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>
static void ms(long n){struct timespec t;t.tv_sec=n/1000;t.tv_nsec=(n%1000)*1000000L;nanosleep(&t,NULL);}
int main(int c,char **v)
{
	struct stat s;struct timespec a,b;long n;char *e;
	if(c<2||c>3)return 2;
	n=strtol(v[1],&e,10);if(*e||n<1||n>2000)return 2;
	if(c==2){ms(n);return 0;}
	clock_gettime(CLOCK_MONOTONIC,&a);
	for(;;){
		if(!stat(v[2],&s)&&s.st_size>0)return 0;
		clock_gettime(CLOCK_MONOTONIC,&b);
		if((b.tv_sec-a.tv_sec)*1000L+(b.tv_nsec-a.tv_nsec)/1000000L>=n)return 1;
		ms(20);
	}
}
