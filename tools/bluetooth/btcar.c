/* SPDX-License-Identifier: GPL-3.0-only
 * btcar list FILE       own Bluetooth address and paired phones to FILE (kept in memory only), and what each phone offers
 * btcar open            opens Bluetooth and waits until it is open
 * btcar call            0: a call is going on in Audi's hands-free, 1: none, 2: no answer
 * btcar connect FILE N  calls the CarPlay service of the phones in FILE again and again for N seconds at most; then stays until stopped.
 *                       Audi's program gives one error for "not there", "not ready" and "no such service": state, services and times tell them apart
 * btcar keep DIR        runs as long as wireless CarPlay is on: calls the CarPlay service of a phone that is connected, says so in DIR/iphone,
 *                       and after the channel ended (phone hung up, or DIR/done appeared) waits a little and calls again.
 *                       DIR/hold: call nobody (a cable session).
 *                       An Android phone calls the car instead (service 'AHA' in Audi's words): answered when it is paired and is no iPhone; DIR/android.
 *                       Nothing is asked of Audi's program more often than every 3 s.
 * Talks to Audi's phone program over /dev/scp_pss. Prints no names and only the last two digits of an address.
 * Exit: 0 yes, 1 no, 66 no phone program. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <pthread.h>
#define MAX 32
static int fd,call=10;static char in[16384];static size_t have;
static char adr[MAX][18],state[MAX][24];static int near_[MAX],count;
static long secs(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (long)t.tv_sec;}
static int put(const char *s){size_t n=strlen(s);return write(fd,s,n)==(ssize_t)n?0:-1;}
static char caller[18];static int is_adr(const char *);
/* "a phone calls our service": may come at any moment, also in the middle of an answer */
static void events(void){char *p=in,*e,*a;while((p=strstr(p,"NAME=BSS_GAP_SERVICE_REQUEST "))&&(e=strchr(p,';'))){*p='-';
  a=strstr(p,"address='");if(a&&a<e&&is_adr(a+9)){char *s=strstr(p,"service='AHA'");if(s&&s<e){memcpy(caller,a+9,17);caller[17]=0;}}p=e;}}
/* Audi's device keeps a reader until something comes, whatever we ask for, and no signal frees it (emulator, 1 Jan 2027: a phone that
 * hung up was not noticed). So a thread of its own reads, and nothing else ever waits for the device. */
static pthread_mutex_t rl=PTHREAD_MUTEX_INITIALIZER;static char rb[16384];static size_t rn;static volatile sig_atomic_t stop_now;
static void *reader(void *x){static char b[2048];int n;(void)x;
 for(;;){n=(int)read(fd,b,sizeof b);if(stop_now)return NULL;if(n<=0){usleep(50000);continue;}
  pthread_mutex_lock(&rl);if(rn+(size_t)n>sizeof rb)rn=0;memcpy(rb+rn,b,(size_t)n);rn+=(size_t)n;pthread_mutex_unlock(&rl);}}
static int short_read(char *b,size_t z){static int on;static pthread_t t;size_t n;
 if(!on){on=1;if(pthread_create(&t,NULL,reader,NULL)){puts("reader=no_thread");exit(66);}pthread_detach(t);}
 pthread_mutex_lock(&rl);n=rn<z?rn:z;memcpy(b,rb,n);memmove(rb,rb+n,rn-n);rn-=n;pthread_mutex_unlock(&rl);return (int)n;}
/* asked to stop: one harmless question, so that the device lets go of the reader, then out */
static void on_term(int s){(void)s;stop_now=1;}
static void leave(void){char q[60];snprintf(q,sizeof q,"CALL CPCAR:%d BSS_GAP_StatusGet ;",++call);put(q);usleep(300000);puts("keep=stopped");fflush(stdout);_exit(0);}
static void hear(void){int n;if(have>sizeof in-2100){memmove(in,in+8192,have-8192);have-=8192;}
 n=short_read(in+have,2048);if(n>0){int i;for(i=0;i<n;i++)if(!in[have+i])in[have+i]=' ';have+=(size_t)n;in[have]=0;events();}else usleep(50000);}
/* one call; its answer, or NULL when the time is up */
static const char *ask(const char *what,int wait){static char line[400],tag[40];char *p,*e;long end=secs()+wait;
 have=0;in[0]=0;++call;snprintf(line,sizeof line,"CALL CPCAR:%d %s ;",call,what);snprintf(tag,sizeof tag,"RESP CPCAR:%d ",call);
 if(put(line))return NULL;
 while(secs()<=end){hear();if((p=strstr(in,tag))&&(e=strchr(p,';'))){*e=0;return p;}}
 return NULL;}
static const char *word(const char *r,const char *key,char *out,size_t cap){const char *p=r?strstr(r,key):NULL;size_t n=0;
 if(p){p+=strlen(key);while(p[n]&&p[n]!=' '&&p[n]!=';'&&n+1<cap){out[n]=p[n];n++;}}out[n]=0;return n?out:"no_answer";}
static int is_adr(const char *s){int i;for(i=0;i<17;i++)if(i%3==2?s[i]!=':':!strchr("0123456789abcdefABCDEF",s[i])||!s[i])return 0;return 1;}
static int enter(void){long end=secs()+5;
 if((fd=open("/dev/scp_pss",O_RDWR|O_NONBLOCK))<0){printf("phone_program=%s\n",strerror(errno));return -1;}
 if(put("CTRL REGS CPCAR GCF_Version='1.0' INFO='CPCAR:test' VERSION='1.0' CONFIG={ };"))return -1;
 while(secs()<=end&&!strstr(in,"CTRL CNFG"))hear();
 put("CTRL REGA CPCAR ADDR=CPCAR ;");put("CTRL REGF CPCAR ;");usleep(500000);return 0;}
static int list(const char *file){char own[24]="",w[48];const char *r,*p,*c;FILE *f;int i,here=0;
 r=ask("BSS_GAP_LocalAddressGet",5);if((p=r?strstr(r,"address='"):NULL)&&is_adr(p+9)){memcpy(own,p+9,17);own[17]=0;}
 r=ask("BSS_GAP_DeviceListGet",5);
 if(!r||!(p=strstr(r,"address_list={")))printf("phones=no_answer\n");
 else{c=strstr(r,"connection_list={");while(count<MAX&&(p=strchr(p,'\''))&&is_adr(p+1)){memcpy(adr[count],p+1,17);p+=19;
   if(c&&(c=strstr(c,"BSS_GAP_CONNECTION_"))){int k=0;c+=19;while(k<23&&((c[k]>='A'&&c[k]<='Z')||c[k]=='_')){state[count][k]=c[k];k++;}state[count][k]=0;near_[count]=!strcmp(state[count],"SERVICE_CONNECTED")||!strcmp(state[count],"CONNECTED");}count++;}}
 for(i=0;i<count;i++)here+=near_[i];
 printf("own_address=%s phones=%d connected=%d states_given=%s\n",own[0]?"known":"unknown",count,here,r&&strstr(r,"connection_list={")?"yes":"no");
 if(!(f=fopen(file,"w")))return 1;
 fprintf(f,"btmac=%s\n",own);for(i=0;i<count;i++)if(near_[i])fprintf(f,"%s\n",adr[i]);if(!here)for(i=0;i<count;i++)fprintf(f,"%s\n",adr[i]);fclose(f);
 /* only phones that are here: each absent one costs many seconds (car, 29 Dec: 116 s for six) */
 for(i=0;i<count;i++){char q[90];if(!near_[i]){printf("phone ..%s connected=0 state=%s\n",adr[i]+15,state[i][0]?state[i]:"none");continue;}snprintf(q,sizeof q,"BSS_GAP_ServiceListQuery address='%s'",adr[i]);r=ask(q,12);
  printf("phone ..%s connected=%d query=%s\n",adr[i]+15,near_[i],word(r,"error=",w,sizeof w));
  if(r&&(p=strstr(r,"service_list={"))&&(c=strchr(p,'}')))printf(" offers %.*s\n",(int)(c-p-14),p+14);
  if(r&&(p=strstr(r,"profile_list={"))&&(c=strchr(p,'}')))printf(" profiles %.*s\n",(int)(c-p-14),p+14);
  fflush(stdout);}
 return !own[0]||!count?1:here?0:3;} /* 3: paired phones, none connected */
/* what Audi's program says about one phone now */
static const char *now(const char *a,char *out,size_t cap){const char *r=ask("BSS_GAP_DeviceListGet",5),*p,*c,*e;size_t k=0;snprintf(out,cap,"unknown");
 if(!r||!(p=strstr(r,"address_list={"))||!(c=strstr(r,"connection_list={"))||!(e=strchr(p,'}')))return out;
 while((p=strchr(p,'\''))&&p<e&&is_adr(p+1)){if(!(c=strstr(c,"BSS_GAP_CONNECTION_")))return out;c+=19;
  if(!strncmp(p+1,a,17)){while(k+1<cap&&((c[k]>='A'&&c[k]<='Z')||c[k]=='_')){out[k]=c[k];k++;}out[k]=0;return out;}p+=19;}
 snprintf(out,cap,"not_listed");return out;}
static int is_open(void){char w[48];int k;for(k=0;k<12;k++){if(!strcmp(word(ask("BSS_GAP_StatusGet",3),"status=",w,sizeof w),"BSS_GAP_OPEN"))return 1;sleep(1);}return 0;}
/* --- keep: one phone at a time, never in a hurry --- */
static const char *dir;static char kp[200];
static const char *at(const char *n){snprintf(kp,sizeof kp,"%s/%s",dir,n);return kp;}
static int there(const char *n){return !access(at(n),F_OK);}
static void say_phone(const char *kind,const char *a){char tmp[200];FILE *f;if(!a){unlink(at("iphone"));unlink(at("android"));return;}
 snprintf(tmp,sizeof tmp,"%s/new",dir);if((f=fopen(tmp,"w"))){fprintf(f,"%s\n",a);fclose(f);rename(tmp,at(kind));}}
struct seen{char a[18];long next;int no,iphone;};
/* seconds until this phone is called again: an Android phone answers "no such service" each time, an iPhone just after a restart too */
static int pause_for(int no){static const int s[]={3,5,8,15,30,60};return s[no<6?no:5];}
static int fill(void){const char *r=ask("BSS_GAP_DeviceListGet",5),*p,*c,*e;count=0;
 if(!r)return -1;
 if(!(p=strstr(r,"address_list={"))||!(e=strchr(p,'}'))||!(c=strstr(r,"connection_list={")))return 0;
 while(count<MAX&&(p=strchr(p,'\''))&&p<e&&is_adr(p+1)){int k=0;memcpy(adr[count],p+1,17);adr[count][17]=0;p+=19;
  if(!(c=strstr(c,"BSS_GAP_CONNECTION_")))break;c+=19;while(k<23&&((c[k]>='A'&&c[k]<='Z')||c[k]=='_')){state[count][k]=c[k];k++;}state[count][k]=0;
  near_[count]=!strcmp(state[count],"SERVICE_CONNECTED")||!strcmp(state[count],"CONNECTED");count++;}
 return count;}
static int keep(const char *d){
 static struct seen s[MAX];int n=0,i,k,handle=0,quiet=0,lost=0;const char *dev="/dev/spp1";char w[48],q[160],who[18]="";const char *a,*h;long since=0;
 dir=d;say_phone(NULL,NULL);unlink(at("done"));
 printf("keep=events result=%s\n",word(ask("BSS_GAP_RegisterEvents event_list={ 'BSS_GAP_SERVICE_REQUEST' }",5),"error=",w,sizeof w));
 /* DIR/last: the phone of last time. Our start dropped it, and Audi's menus do not call it back: we do, as they would, while no phone is here */
 char last[18]="";int tries=0;long next=secs()+4;FILE *lf=fopen(at("last"),"r");if(lf){char l[64];if(fgets(l,sizeof l,lf)&&is_adr(l)){memcpy(last,l,17);last[17]=0;}fclose(lf);}
 signal(SIGTERM,on_term);
 for(;;){
  if(stop_now)leave();
  if(who[0]){ /* a channel is open: only look whether it still is */
   int gone=access(dev,F_OK),done=there("done");
   if(!gone&&!done){have=0;hear();usleep(300000);continue;}
   say_phone(NULL,NULL);
   if(!gone){snprintf(q,sizeof q,"BSS_SPP_Disconnect handle=%d",handle);printf("keep=we_close result=%s\n",word(ask(q,10),"result=",w,sizeof w));}
   else printf("keep=phone_closed after=%ld\n",secs()-since);
   unlink(at("done"));
   for(k=0;k<n;k++)if(!strcmp(s[k].a,who)){s[k].no=secs()-since<20?s[k].no+1:0;s[k].next=secs()+pause_for(s[k].no);}
   who[0]=0;continue;}
  sleep(3);
  if(there("hold")){if(!quiet)puts("keep=held");quiet=1;continue;}
  if(quiet){puts("keep=goes_on");quiet=0;}
  if((i=fill())<0){if(++lost==5){puts("keep=phone_program_silent");return 66;}continue;}lost=0;
  for(i=0;i<count;i++){long t0;if(!near_[i])continue;
   for(k=0;k<n&&strcmp(s[k].a,adr[i]);k++);
   if(k==n){if(n==MAX)n=0,k=0;memset(&s[k],0,sizeof s[k]);strcpy(s[k].a,adr[i]);s[k].next=secs();n=k+1;printf("keep=phone_connected ..%s\n",adr[i]+15);}
   if(secs()<s[k].next)continue;
   snprintf(q,sizeof q,"BSS_SPP_Connect instance='CarPlay' address='%s'",adr[i]);t0=secs();a=ask(q,25);h=a?strstr(a,"handle="):NULL;handle=h?atoi(h+7):1;
   word(a,"result=",w,sizeof w);
   if(strcmp(w,"BSS_SPP_OK")){s[k].no++;s[k].next=secs()+pause_for(s[k].no);if(s[k].no<=6)printf("keep=no_channel ..%s result=%s took=%ld again_in=%d\n",adr[i]+15,w,secs()-t0,pause_for(s[k].no));continue;}
   for(lost=0;lost<20&&access("/dev/spp1",F_OK);lost++)usleep(100000);lost=0;
   if(access("/dev/spp1",F_OK)){puts("keep=channel_without_device");s[k].no++;s[k].next=secs()+pause_for(s[k].no);continue;}
   since=secs();strcpy(who,adr[i]);printf("keep=channel_open ..%s took=%ld handle=%d\n",who+15,since-t0,handle);s[k].iphone=1;dev="/dev/spp1";say_phone("iphone",who);break;}
  /* an Android phone calls. Known to be no iPhone: our own call to it found no CarPlay service */
  if(caller[0]&&!who[0]){for(i=0;i<count&&strcmp(adr[i],caller);i++);for(k=0;k<n&&strcmp(s[k].a,caller);k++);
   if(i==count){printf("keep=stranger_calls ..%s left_alone\n",caller+15);caller[0]=0;}
   else if(k<n&&s[k].iphone)caller[0]=0;
   else if(k<n&&s[k].no){long t0=secs();char c[18];strcpy(c,caller);caller[0]=0;snprintf(q,sizeof q,"BSS_SPP_Connect instance='Serial' address='%s'",c);a=ask(q,10);h=a?strstr(a,"handle="):NULL;handle=h?atoi(h+7):0;word(a,"result=",w,sizeof w);
    for(lost=0;lost<20&&!strcmp(w,"BSS_SPP_OK")&&access("/dev/spp0",F_OK);lost++)usleep(100000);lost=0;
    if(strcmp(w,"BSS_SPP_OK")||access("/dev/spp0",F_OK))printf("keep=answer_failed ..%s result=%s\n",c+15,w);
    else{dev="/dev/spp0";since=secs();strcpy(who,c);printf("keep=android_channel_open ..%s took=%ld handle=%d\n",who+15,since-t0,handle);say_phone("android",who);}}}
  for(i=0;i<count&&!near_[i];i++);
  if(who[0])strcpy(last,who);
  if(i<count)tries=0,next=secs()+10;
  else if(last[0]&&secs()>=next){long t0=secs();for(i=0;i<count&&strcmp(adr[i],last);i++);
   if(i==count){printf("keep=last_phone_not_paired ..%s\n",last+15);last[0]=0;}
   else{snprintf(q,sizeof q,"BSS_GAP_ServiceConnect device='PhoneCtrl' instance='Bluephone' address='%s' service='HFPGW'",last);word(ask(q,20),"error=",w,sizeof w);
    if(++tries<=5)printf("keep=calls_phone_back ..%s result=%s took=%ld\n",last+15,w,secs()-t0);next=secs()+(tries<8?8:60);}}
  /* a phone that left is called at once when it comes back */
  for(k=0;k<n;k++){for(i=0;i<count&&(strcmp(adr[i],s[k].a)||!near_[i]);i++);if(i==count&&!(who[0]&&!strcmp(who,s[k].a))){printf("keep=phone_left ..%s\n",s[k].a+15);s[k]=s[--n];k--;}}
 }}
int main(int c,char **v){
 char w[48],l[64];FILE *f;int i,ok;long end,start;
 setvbuf(stdout,NULL,_IOLBF,0);
 if(c<2)return 64;
 if(enter())return 66;
 if(!strcmp(v[1],"list")&&c>2)return list(v[2]);
 if(!strcmp(v[1],"call")){const char *a=ask("Bluephone_GetCallList",5),*p=a;int busy=0;if(!a){puts("call=no_answer");return 2;}
  while((p=strstr(p,"PHONE_CALLSTATE_"))){p+=16;if(strncmp(p,"IDLE",4))busy=1;}printf("call=%s\n",busy?"yes":"no");return !busy;}
 if(!strcmp(v[1],"open")){printf("open=%s\n",word(ask("BSS_GAP_Open",10),"error=",w,sizeof w));ok=is_open();printf("bluetooth=%s\n",ok?"open":"closed");return !ok;}
 if(!strcmp(v[1],"keep")&&c>2)return keep(v[2]);
 if(strcmp(v[1],"connect")||c<4||!(f=fopen(v[2],"r")))return 64;
 while(count<MAX&&fgets(l,sizeof l,f))if(is_adr(l))memcpy(adr[count++],l,17);
 fclose(f);end=secs()+atoi(v[3]);
 start=secs();
 while(count&&secs()<end)for(i=0;i<count&&secs()<end;i++){char q[160],s[24];long t0;const char *a;
  /* the restart of the phone program dropped the phone (seen in the car, 31 Dec): connect it as Audi's menus do */
  if(!strstr(now(adr[i],s,sizeof s),"CONNECTED")||!strncmp(s,"NOT",3)||!strncmp(s,"DIS",3)){
   snprintf(q,sizeof q,"BSS_GAP_ServiceConnect device='PhoneCtrl' instance='Bluephone' address='%.17s' service='HFPGW'",adr[i]);t0=secs();a=ask(q,20);
   printf("t=%ld phone ..%s state=%s reconnect=%s took=%ld\n",t0-start,adr[i]+15,s,word(a,"error=",w,sizeof w),secs()-t0);now(adr[i],s,sizeof s);}
  snprintf(q,sizeof q,"BSS_SPP_Connect instance='CarPlay' address='%s'",adr[i]);t0=secs();
  word(ask(q,25),"result=",w,sizeof w);printf("t=%ld phone ..%s state=%s channel=%s took=%ld\n",t0-start,adr[i]+15,s,w,secs()-t0);
  if(!strcmp(w,"BSS_SPP_OK")){for(;;){have=0;hear();}}
  /* can it be reached at all? */
  snprintf(q,sizeof q,"BSS_GAP_ServiceListQuery address='%s'",adr[i]);t0=secs();a=ask(q,12);
  printf("t=%ld phone ..%s services=%s took=%ld state=%s\n",t0-start,adr[i]+15,word(a,"error=",w,sizeof w),secs()-t0,now(adr[i],s,sizeof s));
  sleep(3);}
 return 1;}
