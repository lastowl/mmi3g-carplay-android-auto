/* SPDX-License-Identifier: GPL-3.0-only. See air.h. */
#include "air.h"
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <net/if_dl.h>
#ifdef __QNX__ /* the kit has no ifaddrs.h; libsocket.so.2 has the functions (NetBSD's layout) */
struct ifaddrs {struct ifaddrs *ifa_next;char *ifa_name;unsigned ifa_flags;struct sockaddr *ifa_addr,*ifa_netmask,*ifa_dstaddr;void *ifa_data;};
extern int getifaddrs(struct ifaddrs **);extern void freeifaddrs(struct ifaddrs *);
#else
#include <ifaddrs.h>
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
/* The QNX kit has no net/bpf.h. These numbers and layouts are the same in NetBSD (io-pkt's origin) and macOS. */
struct air_insn {uint16_t code;uint8_t jt,jf;uint32_t k;};
struct air_program {unsigned len;struct air_insn *insns;};
struct air_version {uint16_t major,minor;};
#define A_SBLEN   _IOWR('B',102,unsigned)
#define A_SETF    _IOW('B',103,struct air_program)
#define A_PROMISC _IO('B',105)
#define A_GDLT    _IOR('B',106,unsigned)
#define A_SETIF   _IOW('B',108,struct ifreq)
#define A_IMMED   _IOW('B',112,unsigned)
#define A_VERSION _IOR('B',113,struct air_version)
#define A_HDRCMPLT _IOW('B',117,unsigned)
#define HEAD 18              /* time 8, caught 4, length 4, header length 2 */
#define ROUND(x) (((x)+3u)&~3u)
#define FRAME 1514
struct mmi_air {int fd;unsigned size;unsigned char *buffer,mac[6];const char *filter;struct mmi_air_counts n;};
/* the filter's rule once more in our own code: the system may refuse the filter, and a frame may wait from before it */
static int ours(const unsigned char *p,const unsigned char *mac){
 return p[12]==0x86&&p[13]==0xdd&&memcmp(p+6,mac,6)&&((p[0]&1)||!memcmp(p,mac,6));
}
#ifdef __QNXNTO__
#include <devctl.h>
/* the network system is another program and cannot follow our pointer: the list goes along behind the head */
static int set_filter(int fd,struct air_program *p){iov_t v[2];int e;
 SETIOV(v,p,sizeof *p);SETIOV(v+1,p->insns,p->len*sizeof *p->insns);
 e=devctlv(fd,A_SETF,2,0,v,NULL,NULL);if(e){errno=e;return -1;}return 0;}
#else
static int set_filter(int fd,struct air_program *p){return ioctl(fd,A_SETF,p);}
#endif
struct pass {struct mmi_air *a;void (*frame)(void *,const unsigned char *,size_t);void *v;int taken;};
static void sift(void *v,const unsigned char *p,size_t n){struct pass *s=v;if(ours(p,s->a->mac)){s->taken++;s->frame(s->v,p,n);}else s->a->n.other++;}
static uint32_t u32(const unsigned char *p){uint32_t v;memcpy(&v,p,4);return v;}
int mmi_air_records(struct mmi_air_counts *c,const unsigned char *p,size_t n,void (*frame)(void *,const unsigned char *,size_t),void *v){
 size_t at=0;int count=0;
 while(n-at>=HEAD){
  uint32_t caught=u32(p+at+8),whole=u32(p+at+12);uint16_t head;size_t step;
  memcpy(&head,p+at+16,2);
  if(head<HEAD||head>n-at||caught>n-at-head){c->damaged++;return count;}
  if(caught<whole)c->cut++;
  else if(caught>=14){c->in++;c->in_bytes+=caught;count++;frame(v,p+at+head,caught);}
  step=ROUND((size_t)head+caught);if(step>=n-at)break;at+=step;
 }
 return count;
}
static int address(const char *name,unsigned char mac[6]){
 struct ifaddrs *all,*i;int rc=-1;
 if(getifaddrs(&all))return -1;
 for(i=all;i;i=i->ifa_next)if(i->ifa_addr&&i->ifa_addr->sa_family==AF_LINK&&!strcmp(i->ifa_name,name)){
  const struct sockaddr_dl *d=(const void *)i->ifa_addr;
  if(d->sdl_alen==6){memcpy(mac,d->sdl_data+d->sdl_nlen,6);rc=0;}
 }
 freeifaddrs(all);return rc;
}
struct mmi_air *mmi_air_open(const char *name,unsigned char mac[6],const char **why){
 struct mmi_air *a=NULL;struct air_version v;struct ifreq r;unsigned one=1,size=65536,dlt=0;int i,fd=-1;char path[24];
 const char *w="name",*filter="";
 if(!name||!*name||strlen(name)>=sizeof r.ifr_name)goto bad;
 w="no_such_interface";if(address(name,mac))goto bad;
 w="open_bpf";fd=open("/dev/bpf",O_RDWR);
 for(i=0;fd<0&&i<32;i++){snprintf(path,sizeof path,"/dev/bpf%d",i);fd=open(path,O_RDWR);if(fd<0&&errno==ENOENT)break;}
 if(fd<0)goto bad;
 fcntl(fd,F_SETFD,FD_CLOEXEC);
 w="bpf_version";if(ioctl(fd,A_VERSION,&v)||v.major!=1)goto bad;
 for(;size>=4096;size/=2)if(!ioctl(fd,A_SBLEN,&size))break; /* the size really used comes back */
 w="bpf_buffer";if(size<4096)goto bad;
 memset(&r,0,sizeof r);strcpy(r.ifr_name,name);
 w="bpf_interface";if(ioctl(fd,A_SETIF,&r))goto bad;
 w="not_ethernet";if(ioctl(fd,A_GDLT,&dlt)||dlt!=1)goto bad;
 w="bpf_settings";if(ioctl(fd,A_IMMED,&one)||ioctl(fd,A_HDRCMPLT,&one))goto bad;
 {/* IPv6, not from ourselves, to us or to a group */
  uint32_t hi=((uint32_t)mac[0]<<24)|((uint32_t)mac[1]<<16)|((uint32_t)mac[2]<<8)|mac[3],lo=((uint32_t)mac[4]<<8)|mac[5];
  struct air_insn f[]={
   {0x28,0,0,12},{0x15,0,10,0x86dd},                  /* type */
   {0x20,0,0,6},{0x15,0,2,hi},{0x28,0,0,10},{0x15,6,0,lo},   /* from us: drop */
   {0x30,0,0,0},{0x45,3,0,1},                        /* group: take */
   {0x20,0,0,0},{0x15,0,2,hi},{0x28,0,0,4},{0x15,1,0,lo},
   {0x06,0,0,0},{0x06,0,0,0xffffffffu}};
  struct air_program p;
  /* jumps are relative to the next instruction: written out here so a change cannot shift them unseen */
  enum {DROP=12,TAKE=13};
  f[1].jf=DROP-2;f[3].jf=6-4;f[5].jt=DROP-6;f[5].jf=0;f[7].jt=TAKE-8;f[7].jf=0;f[9].jf=DROP-10;f[11].jt=TAKE-12;f[11].jf=0;
  p.len=sizeof f/sizeof *f;p.insns=f;filter=set_filter(fd,&p)?"own":"system";
 }
 if(getenv("MMI_AIR_PROMISC"))ioctl(fd,A_PROMISC,0); /* desk only: a Mac's Wi-Fi does not pass on every group */
 w="nonblocking";if(fcntl(fd,F_SETFL,fcntl(fd,F_GETFL)|O_NONBLOCK)<0)goto bad;
 w="memory";a=calloc(1,sizeof *a);if(!a||!(a->buffer=malloc(size)))goto bad;
 a->fd=fd;a->size=size;a->filter=filter;memcpy(a->mac,mac,6);if(why)*why="ok";return a;
bad:i=errno;if(fd>=0)close(fd);free(a);if(why)*why=w;errno=i;return NULL;
}
const char *mmi_air_filter(const struct mmi_air *a){return a->filter;}
int mmi_air_fd(const struct mmi_air *a){return a->fd;}
const struct mmi_air_counts *mmi_air_counts(const struct mmi_air *a){return &a->n;}
int mmi_air_send(struct mmi_air *a,const unsigned char *p,size_t n){
 ssize_t k;if(n<14||n>FRAME)return -1;
 do k=write(a->fd,p,n);while(k<0&&errno==EINTR);
 if(k==(ssize_t)n){a->n.out++;a->n.out_bytes+=n;return 0;}
 if(k<0&&(errno==EAGAIN||errno==ENOBUFS||errno==ENOMEM)){a->n.full++;return 1;}
 return -1;
}
int mmi_air_read(struct mmi_air *a,void (*frame)(void *,const unsigned char *,size_t),void *v){
 struct pass s;int round;s.a=a;s.frame=frame;s.v=v;s.taken=0;
 for(round=0;round<4;round++){
  ssize_t k=read(a->fd,a->buffer,a->size);
  if(k<0)return errno==EAGAIN||errno==EINTR?s.taken:-1;
  if(!k)return s.taken;
  mmi_air_records(&a->n,a->buffer,(size_t)k,sift,&s);
 }
 return s.taken;
}
void mmi_air_close(struct mmi_air *a){if(a){close(a->fd);free(a->buffer);free(a);}}
