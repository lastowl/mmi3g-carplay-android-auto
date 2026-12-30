/* SPDX-License-Identifier: GPL-3.0-only
 * MMI3GApplication (K0942_4) turns control panel bytes into key events with two tables
 * in its memory. Knob table, 0x8883cc0, 12 bytes a knob: byte for clockwise, byte for
 * the other way (FF: skip this one), keyboard, key. Button table, 0x8883d2c, 8 bytes a
 * bit: keyboard, key (0 is Audi's own KEY_INVALID). We change four places in the running
 * program and put them back; nothing on the unit's storage changes and a restart undoes
 * it. Found and tried on Audi's menus in the emulator, 28 Dec 2026 (re-knob/). */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "quiet.h"
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <stdint.h>
#define BASE 0x8883cc0l
#define SIZE 0x100
#define KNOB 0x18                /* the main knob's two bytes */
#define BACK 0xe0                /* key words */
#define PRESS 0xe8
static const struct {unsigned at;unsigned char is[4],quiet[4];int n;} part[3]={
 {KNOB,{6,7},{0xff,0xff},2},{BACK,{13},{0},1},{PRESS,{16},{0},1}};
/* the two tables around those places, so that another firmware is never touched */
static int known(const unsigned char *b){
 static const unsigned char volume[12]={4,5,0,0,1,0,0,0,0x11,0,0,0};unsigned i;
 if(memcmp(b,volume,12)||b[KNOB+4]!=1||b[KNOB+8]!=0x10)return 0;
 for(i=0;i<16;i++){ /* buttons of the first two bytes: 0f 01..07 0e 08..0d 10 */
  static const unsigned char key[16]={15,1,2,3,4,5,6,7,14,8,9,10,11,12,13,16};const unsigned char *e=b+0x6c+i*8;
  if(e[0]!=1||e[1]||e[2]||e[3]||e[5]||e[6]||e[7])return 0;
  if(e[4]!=key[i]&&!(e[4]==0&&(i==14||i==15)))return 0;
 }
 return (b[KNOB]==6&&b[KNOB+1]==7)||(b[KNOB]==0xff&&b[KNOB+1]==0xff)||(b[KNOB]==0xff&&b[KNOB+1]==7)||(b[KNOB]==6&&b[KNOB+1]==0xff);
}
static int look(int fd,unsigned char *b){return lseek(fd,BASE,SEEK_SET)==(off_t)BASE&&read(fd,b,SIZE)==SIZE&&known(b);}
/* The tables are in the read-only part of Audi's program: on the real unit the system refuses the
 * write above (29 Dec: errno 312). Then: find the RAM page Audi's running program uses there,
 * and change the bytes in that page. Only when the page holds exactly what the program shows, and every
 * write is read back through the program; if it does not show there, it is undone at once. RAM only. */
#ifdef __QNX__
extern int mem_offset64(const void *,int,size_t,off64_t *,size_t *);
extern void *mmap_device_memory(void *,size_t,int,int,uint64_t);
extern int munmap_device_memory(void *,size_t);
#define APP "/mnt/ifs-root/usr/apps/MMI3GApplication"
/* The boot image is kept compressed and unpacked to RAM at 0x08010000 (its startup header: ram_paddr, ram_size).
 * Audi's program lies in it as it is, and runs from there; the tables are 0x3bbbcc0 into it. */
#define IMAGE 0x08010000ul
#define IMAGE_SIZE 0x06373004ul
#define TABLES (IMAGE+0x3bbbcc0ul)
static unsigned char *page_rw;static int page_bad,page_by_search;
/* In the car that file is not there (29 Dec, evening: errno 2). So look for the page itself: 4096 bytes in RAM
 * exactly like those Audi's program sees. Only at the address the program's own ELF header
 * names (PhysAddr 0b388000). Looking through the whole image or all RAM found it too, but afterwards no other program
 * started in the emulator (qs2 to qs4, 29 Dec; cause not known): not in the car.
 * Reading only. There can be equal copies that nobody runs: page_write tries one after the other and undoes
 * the change at once where Audi's program does not show it. */
#define SEEN 6
static unsigned long seen_at[SEEN];static unsigned seen_n,seen_next;
static void page_scan(const unsigned char *is,unsigned long from,unsigned long size){
 unsigned long at,win=0x100000ul,k;
 for(at=from&~4095ul;at<from+size&&seen_n<SEEN;at+=win){
  unsigned long n=from+size-at;unsigned char *m;if(n>win)n=win;n&=~4095ul;if(!n)break;
  m=mmap_device_memory(NULL,n,PROT_READ,0,at);if(m==MAP_FAILED)continue;
  for(k=0;k<n&&seen_n<SEEN;k+=4096)
   if(*(volatile uint32_t*)(m+k+(BASE&4095))==*(const uint32_t*)(is+(BASE&4095))&&!memcmp(m+k,is,4096)){
    unsigned i;for(i=0;i<seen_n&&seen_at[i]!=at+k;i++);
    if(i==seen_n)seen_at[seen_n++]=at+k;
   }
  munmap_device_memory(m,n);
 }
}
static unsigned long page_search(int fd,unsigned long page){
 static unsigned char is[4096] __attribute__((aligned(4)));static int stage;
 while(seen_next>=seen_n&&stage<1){
  if(!stage&&(lseek(fd,(off_t)page,SEEK_SET)!=(off_t)page||read(fd,is,4096)!=4096)){fprintf(stderr,"menus_page=unreadable errno=%d\n",errno);return 0;}
  stage++;
  page_scan(is,TABLES&~4095ul,4096);
  fprintf(stderr,"menus_page=searched stage=%d found=%u\n",stage,seen_n);
 }
 if(seen_next>=seen_n)return 0;
 fprintf(stderr,"menus_page=try phys=%08lx expected=%08lx\n",seen_at[seen_next],TABLES&~4095ul);
 return seen_at[seen_next++];
}
static void page_find(int fd){
 unsigned char b[SIZE],*room,*want;void *m;off64_t a=0;size_t c=0;int f,rc,e;
 unsigned long page=(unsigned long)BASE&~4095ul,pa;const char *way=getenv("MMI_QUIET_ANY");
 page_bad=1;
 f=open(APP,O_RDONLY);
 if(f<0||getenv("MMI_QUIET_SEARCH")){if(f>=0)close(f);pa=page_search(fd,page);if(!pa)return;page_by_search=1;goto have;}
 m=mmap(NULL,4096,PROT_READ,MAP_SHARED,f,(off_t)(page-0x8040000ul));e=errno;close(f);
 if(m==MAP_FAILED){fprintf(stderr,"menus_page=no_file_map errno=%d\n",e);return;}
 memcpy(b,(unsigned char*)m+(BASE-page),SIZE); /* so that the page is there */
 rc=mem_offset64(m,NOFD,1,&a,&c);e=errno;pa=(unsigned long)a;munmap(m,4096);
 fprintf(stderr,"menus_page=at rc=%d errno=%d phys=%08lx expected=%08lx\n",rc,rc?e:0,pa,TABLES&~4095ul);
 if(rc==-1&&e!=EAGAIN)return;
 if(pa!=(TABLES&~4095ul)&&!way){fprintf(stderr,"menus_page=other_place\n");return;}
 if((pa&4095)||pa<IMAGE||pa+4096>IMAGE+IMAGE_SIZE){fprintf(stderr,"menus_page=outside_the_image\n");return;}
have:
 /* same cache colour (address bit 12) as in Audi's program, so that ocbp reaches its cache line too */
 room=mmap(NULL,3*4096,PROT_NONE,MAP_PRIVATE|MAP_ANON,NOFD,0);
 if(room==MAP_FAILED){fprintf(stderr,"menus_page=no_room errno=%d\n",errno);return;}
 want=room+((((uintptr_t)room^page)&4096)?4096:0);
 m=mmap_device_memory(want,4096,PROT_READ|PROT_WRITE,MAP_FIXED,pa);
 if(m==MAP_FAILED){fprintf(stderr,"menus_page=no_map errno=%d\n",errno);return;}
 if(!look(fd,b)||memcmp((unsigned char*)m+(BASE-page),b,SIZE)){fprintf(stderr,"menus_page=not_the_same\n");return;}
 page_rw=m;page_bad=0;
}
static void page_put(volatile unsigned char *d,const unsigned char *v,int n){
 int i;for(i=0;i<n;i++)d[i]=v[i];
 __asm__ __volatile__("ocbp @%0"::"r"(d):"memory"); /* into RAM; the bytes never cross a line */
}
static int page_write(int fd,long at,const unsigned char *v,int n){
 unsigned char old[4],seen[4];volatile unsigned char *d;int i;
 if(!page_rw&&!page_bad)page_find(fd);
 if(page_bad)return -1;
 d=page_rw+(BASE&4095)+at;for(i=0;i<n;i++)old[i]=d[i];
 page_put(d,v,n);
 if(lseek(fd,BASE+at,SEEK_SET)==(off_t)-1||read(fd,seen,n)!=n||memcmp(seen,v,n)){
  page_put(d,old,n);page_bad=1;fprintf(stderr,"menus_page=does_not_show undone\n");
  if(page_by_search){munmap_device_memory(page_rw,4096);page_rw=NULL;page_bad=0;return page_write(fd,at,v,n);}
  errno=EIO;return -1;
 }
 return n;
}
#else
static int page_write(int fd,long at,const unsigned char *v,int n){(void)fd;(void)at;(void)v;(void)n;return -1;}
#endif
static int put(int fd,long at,const unsigned char *v,int n){
 static int by_page=-1;
 if(by_page<0){const char *e=getenv("MMI_QUIET_WAY");by_page=e&&!strcmp(e,"page");if(by_page)fprintf(stderr,"menus_quiet=by_page asked\n");}
 if(!by_page){
  if(lseek(fd,BASE+at,SEEK_SET)!=(off_t)-1&&write(fd,v,n)==n)return n;
  if(errno!=312&&errno!=EFAULT&&errno!=EACCES&&errno!=EPERM&&errno!=EROFS)return -1;
  fprintf(stderr,"menus_quiet=by_page errno=%d\n",errno);by_page=1;
 }
 return page_write(fd,at,v,n);
}
static int set(int fd,int on){
 unsigned char b[SIZE];int i;
 if(!look(fd,b))return -1;
 for(i=0;i<3;i++){
  const unsigned char *v=on?part[i].quiet:part[i].is;
  if(!memcmp(b+part[i].at,v,part[i].n))continue;
  if(put(fd,(long)part[i].at,v,part[i].n)!=part[i].n)return -1;
 }
 if(!look(fd,b))return -1;
 for(i=0;i<3;i++)if(memcmp(b+part[i].at,on?part[i].quiet:part[i].is,part[i].n)){errno=EIO;return -1;}
 return 0;
}
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static int pid,given_up;                 /* given_up: no more silencing; putting back is always tried */
static int find(const char *proc){       /* 0: found */
 char p[300];unsigned char b[SIZE];int fd;struct dirent *d;DIR *dir=opendir(proc);
 pid=0;
 if(!dir){fprintf(stderr,"menus_quiet=no_proc errno=%d\n",errno);return -1;}
 while(!pid&&(d=readdir(dir))){
  int n=atoi(d->d_name);
  if(n<=1||n==(int)getpid())continue;
  sprintf(p,"%.200s/%d/as",proc,n);fd=open(p,O_RDONLY);if(fd<0)continue;
  if(look(fd,b))pid=n;
  close(fd);
 }
 closedir(dir);
 if(!pid)fprintf(stderr,"menus_quiet=not_this_firmware\n");
 return pid?0:-1;
}
static int change(const char *proc,int on){
 char p[300];int fd,rc,e,back=0;
 if(on&&given_up)return -1;
 if(!pid&&find(proc)){given_up=1;return -1;}
 sprintf(p,"%.200s/%d/as",proc,pid);fd=open(p,O_RDWR);
 if(fd<0&&!on&&errno==ENOENT){ /* Audi's program was started again: look at the new one */
  if(find(proc))return -1;
  sprintf(p,"%.200s/%d/as",proc,pid);fd=open(p,O_RDWR);
 }
 rc=fd<0?-1:set(fd,on);e=errno;
 if(rc&&fd>=0&&on)back=set(fd,0); /* never leave it half done */
 if(fd>=0)close(fd);
 if(rc){
  fprintf(stderr,"menus_quiet=refused on=%d errno=%d pid=%d rollback=%s\n",on,e,pid,!on?"none":back?"failed":"ok");
  if(on)given_up=1;
  return back?-2:-1;
 }
 fprintf(stderr,"menus_quiet=%d pid=%d\n",on,pid);
 return 0;
}
/* The receiver's main loop says that it is alive. When it stops (a USB call that hangs,
 * say) while the menus are quiet, another thread gives Audi's menus the knob back. */
static int is_on;static unsigned beat;
int mmi_menus_quiet_at(const char *proc,int on){
 int rc;pthread_mutex_lock(&lock);rc=change(proc,on);
 if(on)is_on=rc==0||rc==-2;else if(!rc)is_on=0;
 pthread_mutex_unlock(&lock);return rc;
}
int mmi_menus_quiet(int on){return mmi_menus_quiet_at("/proc",on);}
void mmi_menus_beat(unsigned ms){pthread_mutex_lock(&lock);beat=ms;pthread_mutex_unlock(&lock);}
void mmi_menus_check_at(const char *proc,unsigned ms){
 pthread_mutex_lock(&lock);
 if(is_on&&ms-beat>2000&&ms-beat<0x80000000u){
  given_up=1;fprintf(stderr,"menus_quiet=main_loop_stopped ms=%u\n",ms-beat);
  if(!change(proc,0))is_on=0;
 }
 pthread_mutex_unlock(&lock);
}
void mmi_menus_check(unsigned ms){mmi_menus_check_at("/proc",ms);}
int mmi_menus_pid(void){int n;pthread_mutex_lock(&lock);if(!pid)find("/proc");n=pid;pthread_mutex_unlock(&lock);return n;}
