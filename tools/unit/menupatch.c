/* menupatch LSD.JXE PATCH OUT.JAR : on the MMI, makes our menu entry from the unit's own menu program.
 * Audi's menus are one J9 image (rom.classes inside lsd.jxe). For each class the patch names, this turns the J9 form back into an ordinary
 * Java 1.2 class file (always the same way), checks it, and applies the patch, which holds only our additions. Then it checks the result.
 * lsd.jxe is only read. Nothing is written unless every check passes. Exit 0 = OUT.JAR is complete.
 * menupatch LSD.JXE --class NAME OUT : writes one converted class, for making the patch on a computer. */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
static void die(const char *w){printf("menupatch=failed why=%s\n",w);exit(5);}
/* the image */
static const u8 *R;static u32 RN;
static const u8 *at(u32 o,u32 n){if(o>RN||n>RN-o)die("outside_the_image");return R+o;}
static u32 r8(u32 o){return *at(o,1);}
static u32 r16(u32 o){const u8 *p=at(o,2);return p[0]|(u32)p[1]<<8;}
static u32 r32(u32 o){const u8 *p=at(o,4);return p[0]|(u32)p[1]<<8|(u32)p[2]<<16|(u32)p[3]<<24;}
static u32 srp(u32 o){return o+r32(o);}                     /* self-relative pointer */
typedef struct{const u8 *p;u32 n;} str;
static str text(u32 o){str s;s.n=r16(o);s.p=at(o+2,s.n);return s;}
static str tref(u32 o){str s={(const u8*)"",0};return r32(o)?text(srp(o)):s;}
static str lit(const char *c){str s;s.p=(const u8*)c;s.n=(u32)strlen(c);return s;}
static int eq(str a,str b){return a.n==b.n&&!memcmp(a.p,b.p,a.n);}
/* growing output */
typedef struct{u8 *b;u32 n,cap;} buf;
static void room(buf *o,u32 n){if(o->n+n>o->cap){o->cap=(o->n+n)*2+4096;if(!(o->b=realloc(o->b,o->cap)))die("memory");}}
static void raw(buf *o,const void *p,u32 n){room(o,n);if(n)memcpy(o->b+o->n,p,n);o->n+=n;}
static void w8(buf *o,u32 v){room(o,1);o->b[o->n++]=(u8)v;}
static void w16(buf *o,u32 v){w8(o,v>>8);w8(o,v);}
static void w32(buf *o,u32 v){w16(o,v>>16);w16(o,v);}
static void p16(buf *o,u32 at_,u32 v){o->b[at_]=(u8)(v>>8);o->b[at_+1]=(u8)v;}
static void p32(buf *o,u32 at_,u32 v){p16(o,at_,v>>16);p16(o,at_+2,v);}
/* constant pool */
enum{UTF=1,INT=3,FLT=4,LNG=5,DBL=6,CLS=7,STR=8,FLD=9,MTH=10,IFM=11,NAT=12,GAP=0};
typedef struct{u8 tag;u32 a,b;str s;} cpe;
static cpe *P;static u32 pn,pcap,slots;static u16 *map;      /* map: slot of the image -> index in the class file */
static u32 add(u32 tag,u32 a,u32 b,str s){if(pn==pcap){pcap=pcap*2+256;if(!(P=realloc(P,pcap*sizeof *P)))die("memory");}
 P[pn].tag=(u8)tag;P[pn].a=a;P[pn].b=b;P[pn].s=s;if(pn>65000)die("pool_too_big");return pn++;}
static const str none={0,0};
static u32 utf(str s){u32 i;for(i=1;i<pn;i++)if(P[i].tag==UTF&&eq(P[i].s,s))return i;return add(UTF,0,0,s);}
static u32 pair(u32 tag,u32 a,u32 b){u32 i;for(i=1;i<pn;i++)if(P[i].tag==tag&&P[i].a==a&&P[i].b==b)return i;return add(tag,a,b,none);}
static u32 cls(str s){return pair(CLS,utf(s),0);}
static u32 cp(u32 slot){if(slot>=slots)die("bad_slot");return map[slot];}
static u32 argn(str d){u32 i=1,n=0;if(!d.n||d.p[0]!='(')die("bad_descriptor");
 while(i<d.n&&d.p[i]!=')'){u8 c=d.p[i];if(c=='J'||c=='D')n+=2;else{n++;while(i<d.n&&d.p[i]=='[')i++;if(i<d.n&&d.p[i]=='L')while(i<d.n&&d.p[i]!=';')i++;}i++;}
 return n;}
static u8 retop(str d){u8 c=0;u32 i;for(i=0;i+1<d.n;i++)if(d.p[i]==')'){c=d.p[i+1];break;}
 switch(c){case 'V':return 0xb1;case 'I':case 'B':case 'Z':case 'S':case 'C':return 0xac;case 'J':return 0xad;case 'F':return 0xae;case 'D':return 0xaf;case 'L':case '[':return 0xb0;}die("bad_return");return 0;}
/* methods of the class itself, for calls the image maker changed */
typedef struct{str n,d;u32 f;} own;static own *M;static u32 mn;
static u32 ilen(u32 c,u32 i,u32 end){u32 op=r8(c+i),b;int32_t lo,hi;
 if(op==0x10||op==0x12||(op>=0x15&&op<=0x19)||(op>=0x36&&op<=0x3a)||op==0xa9||op==0xbc)return 2;
 if(op==0x11||op==0x13||op==0x14||op==0x84||(op>=0x99&&op<=0xa8)||(op>=0xb2&&op<=0xb9)||op==0xbb||op==0xbd||op==0xc0||op==0xc1||op==0xc6||op==0xc7||op==0xf9)return 3;
 if(op==0xc5||(op>=0xcb&&op<=0xd4))return 4;
 if(op==0xc8||op==0xe7)return 5;
 if(op==0xd5)return 6;
 if(op==0xaa||op==0xab){b=(i+4)&~3u;if(op==0xab){hi=(int32_t)r32(c+b+4);if(hi<0||hi>65535)die("bad_switch");return b+8+(u32)hi*8-i;}
  lo=(int32_t)r32(c+b+4);hi=(int32_t)r32(c+b+8);if(hi<lo||hi-lo>65535)die("bad_switch");return b+12+(u32)(hi-lo+1)*4-i;}
 (void)end;return 1;}
typedef struct{u32 pos,to,from,wide;} fix;
/* one method's code; returns the new length, off[] = new place of every old instruction */
static void code(buf *o,u32 c,u32 len,str sig,str self,u32 *off,u32 *outlen){static fix *F;static u32 fcap;u32 fn=0,i=0,s=o->n,last=0,lastop=0,k;
#define JUMP(t,w) do{if(fn==fcap){fcap=fcap*2+256;if(!(F=realloc(F,fcap*sizeof *F)))die("memory");}F[fn].pos=o->n;F[fn].to=(t);F[fn].from=i;F[fn].wide=(w);fn++;if(w)w32(o,0);else w16(o,0);}while(0)
 for(k=0;k<=len;k++)off[k]=0xffffffffu;
 while(i<len){u32 op=r8(c+i),n=ilen(c,i,len),start=o->n,x;off[i]=o->n-s;if(i+n>len)die("code_ends_early");
  if((op>=0xb2&&op<=0xb8)||op==0xbb||op==0xbd||op==0xc0||op==0xc1||op==0x13){x=cp(r16(c+i+1));
   if(op==0xb7){cpe *m=&P[x],*t=&P[m->b];str cn=P[P[m->a].a].s,nn=P[t->a].s,dd=P[t->b].s;int v=0;     /* final methods were called with invokevirtual */
    static const char *const of[][2]={{"wait","()V"},{"wait","(J)V"},{"wait","(JI)V"},{"notify","()V"},{"notifyAll","()V"},{"getClass","()Ljava/lang/Class;"}};
    for(k=0;k<6;k++)if(eq(nn,lit(of[k][0]))&&eq(dd,lit(of[k][1])))v=1;
    if(eq(cn,self))for(k=0;k<mn;k++)if((M[k].f&0x12)==0x10&&eq(M[k].n,nn)&&eq(M[k].d,dd))v=1;
    if(v)op=0xb6;}
   w8(o,op);w16(o,x);}
  else if(op==0x14||op==0xf9){w8(o,0x14);w16(o,cp(r16(c+i+1)));}
  else if(op==0x12){x=cp(r8(c+i+1));if(x>255){w8(o,0x13);w16(o,x);}else{w8(o,0x12);w8(o,x);}}
  else if(op==0xb9||op==0xe7){x=cp(r16(c+i+(op==0xe7?3:1)));if(P[x].tag!=IFM)die("not_an_interface_call");w8(o,0xb9);w16(o,x);w8(o,argn(P[P[P[x].b].b].s)+1);w8(o,0);if(op==0xb9&&i+4<len&&!r8(c+i+3)&&!r8(c+i+4))n=5;}
  else if(op==0xc5){w8(o,op);w16(o,cp(r16(c+i+1)));w8(o,r8(c+i+3));}
  else if(op==0xd5){w8(o,0xc4);w8(o,0x84);w16(o,r16(c+i+1));w16(o,r16(c+i+3));}
  else if(op>=0xcb&&op<=0xd4){w8(o,0xc4);w8(o,op<=0xcf?op-0xcb+0x15:op-0xd0+0x36);w16(o,r16(c+i+1));}
  else if(op==0x11){w8(o,op);w16(o,r16(c+i+1));}
  else if((op>=0x99&&op<=0xa8)||op==0xc6||op==0xc7){w8(o,op);JUMP(i+(u32)(int32_t)(int16_t)r16(c+i+1),0);}
  else if(op==0xc8){w8(o,op);JUMP(i+r32(c+i+1),1);}
  else if(op==0xaa||op==0xab){u32 b=(i+4)&~3u,cnt,step=op==0xab?8:4,h=op==0xab?8:12;w8(o,op);while((o->n-s)&3)w8(o,0);
   JUMP(i+r32(c+b),1);w32(o,r32(c+b+4));if(op==0xaa)w32(o,r32(c+b+8));cnt=(i+n-b-h)/step;
   for(k=0;k<cnt;k++){if(op==0xab)w32(o,r32(c+b+h+k*8));JUMP(i+r32(c+b+h+k*step+step-4),1);}}
  else if(op==0xd7)w8(o,0x2a);
  else if(op==0xac||op==0xad||op==0xae||op==0xaf||op==0xb0||op==0xb1||op==0xe4||op==0xe5)w8(o,retop(sig));
  else if(op<=0xc4||op==0xc2||op==0xc3)raw(o,at(c+i,n),n);
  else die("unknown_instruction");
  if(op){last=o->n-s;lastop=o->b[start];}
  i+=n;}
 off[len]=o->n-s;
 for(k=0;k<fn;k++){u32 d;if(F[k].to>len||off[F[k].to]==0xffffffffu)die("bad_jump");d=off[F[k].to]-off[F[k].from];if(F[k].wide)p32(o,F[k].pos,d);else{if((int32_t)d>32767||(int32_t)d<-32768)die("far_jump");p16(o,F[k].pos,d);}}
 /* the image fills code up to four bytes with empty instructions */
 if((lastop>=0xac&&lastop<=0xb1)||lastop==0xbf||lastop==0xa7||lastop==0xc8||lastop==0xaa||lastop==0xab||lastop==0xa9){for(k=last;k<o->n-s&&!o->b[s+k];k++);if(k==o->n-s){o->n=s+last;for(k=0;k<=len;k++)if(off[k]!=0xffffffffu&&off[k]>last)off[k]=last;}}
 *outlen=o->n-s;}
static u32 place(u32 *off,u32 len,u32 v){if(v>len||off[v]==0xffffffffu)die("bad_exception_range");return off[v];}
static void convert(const char *name,buf *out){u32 cnt=r32(12),toc=srp(20),i,j,c=0,me,sup,mc,mo,fc,fo,ram,shp,kr,base;str self;u8 *kind;buf o={0,0,0};u32 *off=NULL,offn=0;
 for(i=0;i<cnt;i++)if(eq(tref(toc+8*i),lit(name))){c=srp(toc+8*i+4);break;}
 if(!c)die("class_not_found");
 self=tref(c+8);ram=r32(c+52);slots=r32(c+56);if(slots>60000||ram>slots)die("odd_class");shp=srp(c+72);base=c+104;
 free(map);if(!(map=calloc(slots+1,2))||!(kind=calloc(slots+1,1)))die("memory");
 if(r32(c+76))for(kr=srp(c+76);;){u32 k=r8(kr++),n;if(k==0xff)break;n=r8(kr++);while(n--){j=k&1?r8(kr):r16(kr);kr+=k&1?1:2;if(j>=slots)die("odd_kinds");kind[j]=(u8)(k&1?k+1:k);}}
 pn=0;add(GAP,0,0,none);
 /* first every slot in order, so numbers stay small; what they point at follows */
 for(i=0;i<slots;i++){u32 w=r32(base+8*i),v=r32(base+8*i+4),sh=i<ram?(r32(shp+(i/8)*4)>>(4*(i%8)))&15:99;
  if(sh==99){map[i]=(u16)add(kind[i]==6?DBL:LNG,v,w,none);add(GAP,0,0,none);}
  else if(sh==1)map[i]=(u16)add(STR,0xffffffffu,0,none);
  else if(sh==2)map[i]=(u16)add(CLS,0xffffffffu,0,none);
  else if(sh==0&&v==0)map[i]=(u16)add(kind[i]==16?FLT:INT,w,0,none);
  else map[i]=(u16)add(FLD,0xffffffffu,0,none);}
 for(i=0;i<slots;i++){u32 x=map[i],w=base+8*i;str t;if(P[x].a!=0xffffffffu)continue;
  if(P[x].tag==STR){j=utf(tref(w));P[x].a=j;}
  else if(P[x].tag==CLS){t=tref(w);if(!t.n)t=lit("java/lang/Object");j=utf(t);P[x].a=j;}}
 for(i=0;i<slots;i++){u32 x=map[i],q,a,b;str d;if(P[x].tag!=FLD||P[x].a!=0xffffffffu)continue;
  q=r32(base+8*i);if(q>=ram||P[map[q]].tag!=CLS)die("odd_reference");a=map[q];if(!r32(base+8*q))a=cls(self);
  q=srp(base+8*i+4);d=tref(q+4);b=pair(NAT,utf(tref(q)),utf(d));P[x].tag=d.n&&d.p[0]=='('?MTH:FLD;P[x].a=a;P[x].b=b;}
 me=cls(self);sup=cls(tref(c+12));
 mc=r32(c+28);mo=srp(c+32);fc=r32(c+36);fo=srp(c+40);if(mc>5000||fc>5000)die("odd_class");
 free(M);if(!(M=calloc(mc+1,sizeof *M)))die("memory");mn=mc;
 {u32 nf=r32(c+20),q=srp(c+24);w16(&o,(r32(c+16)&0x0631)|(r32(c+16)&0x200?0:0x20));w16(&o,me);w16(&o,sup);w16(&o,nf);for(i=0;i<nf;i++)w16(&o,cls(tref(q+4*i)));}
 w16(&o,fc);
 for(i=0;i<fc;i++){str n=tref(fo),d=tref(fo+4);u32 f=r32(fo+8),v=0,v2=0,k=0;fo+=12;
  if(f&0x400000){v=r32(fo);fo+=4;if(f&0x40000){v2=r32(fo);fo+=4;}}
  if(f&0x40000000)die("newer_java");
  w16(&o,f&0xdf);w16(&o,utf(n));w16(&o,utf(d));
  if((f&0x400000)&&(f&0x18)==0x18){switch(d.p[0]){case 'I':case 'S':case 'B':case 'C':case 'Z':k=pair(INT,v,0);break;case 'F':k=pair(FLT,v,0);break;
    case 'J':case 'D':k=add(d.p[0]=='J'?LNG:DBL,v2,v,none);add(GAP,0,0,none);break;case 'L':k=cp(v);if(P[k].tag!=STR)die("odd_constant");break;default:die("odd_constant");}
   w16(&o,1);w16(&o,utf(lit("ConstantValue")));w32(&o,2);w16(&o,k);}
  else w16(&o,0);}
 w16(&o,mc);
 {u32 pass,q;for(pass=0;pass<2;pass++){q=mo;
  for(i=0;i<mc;i++){str n=tref(q),d=tref(q+4);u32 f=r32(q+8),stack=r16(q+12),len=0,tmp=0,bc=0,nc=0,nt=0,ex=0,at_,atn=0,cl,k;
   if(f&0x2000000)die("newer_java");
   if(f&0x100){u32 ac=r8(q+20);q=(q+22+ac+3)&~3u;}
   else{len=r16(q+14)*4;tmp=r16(q+18);bc=q+20;q=(bc+len+3)&~3u;}
   if(f&0x20000){nc=r16(q);nt=r16(q+2);ex=q+4;q=ex+nc*16+nt*4;}
   if(f&0x400000)q+=4;
   if(!pass){M[i].n=n;M[i].d=d;M[i].f=f;for(k=0;k<len&&!(f&0x500);k+=ilen(bc,k,len)){u32 op=r8(bc+k),x;if(op==0xb9||op==0xe7){x=cp(r16(bc+k+(op==0xe7?3:1)));if(P[x].tag!=MTH&&P[x].tag!=IFM)die("odd_interface_call");P[x].tag=IFM;}}continue;}
   w16(&o,f&0xd3f);w16(&o,utf(n));w16(&o,utf(d));at_=o.n;w16(&o,0);
   if(!(f&0x500)){u32 a;atn++;w16(&o,utf(lit("Code")));a=o.n;w32(&o,0);w16(&o,stack);w16(&o,argn(d)+(f&8?0:1)+tmp);w32(&o,0);
    if(len+1>offn){offn=len+1;if(!(off=realloc(off,offn*sizeof *off)))die("memory");}
    code(&o,bc,len,d,self,off,&cl);p32(&o,a+8,cl);w16(&o,nc);
    for(k=0;k<nc;k++){u32 e=ex+16*k,t=r32(e+12);w16(&o,place(off,len,r32(e)));w16(&o,place(off,len,r32(e+4)));w16(&o,place(off,len,r32(e+8)));w16(&o,t?cp(t):0);}
    w16(&o,0);p32(&o,a,o.n-a-4);}
   if(nt){atn++;w16(&o,utf(lit("Exceptions")));w32(&o,2+2*nt);w16(&o,nt);for(k=0;k<nt;k++)w16(&o,cls(tref(ex+nc*16+4*k)));}
   p16(&o,at_,atn);}}}
 w16(&o,0);
 w32(out,0xcafebabe);w16(out,0);w16(out,46);w16(out,pn);
 for(i=1;i<pn;i++){cpe *e=&P[i];if(!e->tag)continue;w8(out,e->tag);
  switch(e->tag){case UTF:w16(out,e->s.n);raw(out,e->s.p,e->s.n);break;case INT:case FLT:w32(out,e->a);break;case LNG:case DBL:w32(out,e->a);w32(out,e->b);break;
   case CLS:case STR:w16(out,e->a);break;default:w16(out,e->a);w16(out,e->b);}}
 raw(out,o.b,o.n);free(o.b);free(off);free(kind);}
/* jar: stored, no dates, so the same input gives the same file */
static u32 ct[256];
static u32 crc(const u8 *b,u32 n){u32 c=~0u,i,k;if(!ct[1])for(i=0;i<256;i++){c=i;for(k=0;k<8;k++)c=c&1?c>>1^0xedb88320u:c>>1;ct[i]=c;}for(c=~0u;n--;)c=ct[(c^*b++)&255]^c>>8;return ~c;}
static void l16(buf *o,u32 v){w8(o,v);w8(o,v>>8);}static void l32(buf *o,u32 v){l16(o,v);l16(o,v>>16);}
static void entry(buf *o,int dir,str n,u32 c,u32 len,u32 where){l32(o,dir?0x02014b50:0x04034b50);if(dir)l16(o,20);l16(o,10);l16(o,0);l16(o,0);l16(o,0);l16(o,0x21);l32(o,c);l32(o,len);l32(o,len);l16(o,n.n);l16(o,0);
 if(dir){l16(o,0);l16(o,0);l16(o,0);l32(o,0);l32(o,where);}raw(o,n.p,n.n);}
static const u8 *load(const char *p,u32 *n){struct stat st;int f=open(p,O_RDONLY);void *m;if(f<0||fstat(f,&st)||st.st_size<=0){if(f>=0)close(f);return NULL;}*n=(u32)st.st_size;
 m=mmap(NULL,*n,PROT_READ,MAP_PRIVATE,f,0);if(m==MAP_FAILED){u32 g=0;ssize_t k;if((m=malloc(*n)))while(g<*n&&(k=read(f,(u8*)m+g,*n-g))>0)g+=(u32)k;if(!m||g!=*n){free(m);m=NULL;}}close(f);return m;}
static int save(const char *p,buf *o){FILE *f=fopen(p,"wb");int ok;if(!f)return 0;ok=fwrite(o->b,1,o->n,f)==o->n;ok=!fclose(f)&&ok;if(!ok)remove(p);return ok;}
static const u8 *Q,*QE;static u32 q32(void){u32 v;if(QE-Q<4)die("patch_ends_early");v=(u32)Q[0]<<24|(u32)Q[1]<<16|(u32)Q[2]<<8|Q[3];Q+=4;return v;}
static const u8 *qn(u32 n){const u8 *p=Q;if((u32)(QE-Q)<n)die("patch_ends_early");Q+=n;return p;}
int main(int ac,char **av){const u8 *j,*p;u32 jn,n,n0,i,cnt;buf jar={0,0,0},dir={0,0,0};char nm[200];
 if(ac<4){fputs("menupatch LSD.JXE PATCH OUT.JAR\n",stderr);return 2;}
 if(!(j=load(av[1],&jn))||jn<64||memcmp(j,"PK\3\4",4)||memcmp(j+30,"rom.classes",11)){puts("menupatch=no_image");return 3;}
 n=30+(j[26]|(u32)j[27]<<8)+(j[28]|(u32)j[29]<<8);RN=j[18]|(u32)j[19]<<8|(u32)j[20]<<16|(u32)j[21]<<24;if(j[8]||j[9]||n>jn||RN>jn-n){puts("menupatch=no_image");return 3;}R=j+n;n0=n;
 if(!strcmp(av[2],"--class")){buf o={0,0,0};if(ac<5)return 2;convert(av[3],&o);return save(av[4],&o)?0:7;}
 if(!(p=load(av[2],&n))||n<16||memcmp(p,"MMIMENU1",8)){puts("menupatch=no_patch");return 4;}
 Q=p+8;QE=p+n;{u32 want=q32();if(want!=RN){printf("menupatch=other_firmware bytes=%lu want=%lu\n",(unsigned long)RN,(unsigned long)want);return 3;}}
 /* the mapped image is the memory that Audi's running menus use too, and has been seen to differ from the file after they were used.
  * Then a copy is read the ordinary way; only one that fits exactly is ever used */
 {u32 want=q32(),is=crc(R,RN);
  if(want!=is){u8 *own=malloc(jn);int f=open(av[1],O_RDONLY);u32 g=0,k,bad=0,first=0;ssize_t r;
   while(own&&f>=0&&g<jn&&(r=read(f,own+g,jn-g>65536?65536:jn-g))>0)g+=(u32)r;
   if(f>=0)close(f);
   if(!own||g!=jn||crc(own+n0,RN)!=want){printf("menupatch=other_firmware sum=%08lx want=%08lx read=%lu of %lu\n",(unsigned long)is,(unsigned long)want,(unsigned long)g,(unsigned long)jn);return 3;}
   for(k=0;k<RN;k++)if(own[n0+k]!=R[k]&&!bad++)first=k;
   printf("menupatch=read_again mapped_differs_bytes=%lu first=%lu\n",(unsigned long)bad,(unsigned long)first);R=own+n0;}}
 cnt=q32();
 for(i=0;i<cnt;i++){buf s={0,0,0},o={0,0,0};str en;u32 from,len,c,op,where=jar.n;n=q32();en.n=n;en.p=qn(n);from=q32();
  if(from){if(n<7||n-6>=sizeof nm)die("name");memcpy(nm,en.p,n-6);nm[n-6]=0;convert(nm,&s);if(q32()!=s.n||q32()!=crc(s.b,s.n))die("converted_class_differs");}
  len=q32();c=q32();
  while((op=q32())!=0){u32 k=q32();if(op==1){u32 a=q32();if(a>s.n||k>s.n-a)die("patch_outside");raw(&o,s.b+a,k);}else if(op==2)raw(&o,qn(k),k);else die("patch_unknown");if(o.n>len)die("patch_too_long");}
  if(o.n!=len||crc(o.b,o.n)!=c)die("result_differs");
  entry(&jar,0,en,c,len,0);raw(&jar,o.b,o.n);entry(&dir,1,en,c,len,where);free(s.b);free(o.b);}
 n=jar.n;raw(&jar,dir.b,dir.n);l32(&jar,0x06054b50);l32(&jar,0);l16(&jar,cnt);l16(&jar,cnt);l32(&jar,dir.n);l32(&jar,n);l16(&jar,0);
 if(!save(av[3],&jar)){puts("menupatch=write_failed");return 7;}
 printf("menupatch=ok classes=%lu bytes=%lu\n",(unsigned long)cnt,(unsigned long)jar.n);return 0;}
