/* SPDX-License-Identifier: GPL-3.0-only. Protocol cross references in PROVENANCE.md. */
#include <stdio.h>
#include "../include/cp_wired.h"
#include "protocol/iap2_csm.h"
#include "gps/car_gps.h"
#include <stdlib.h>
#include <string.h>
#define SLOT 17408u
#define QUEUE 4u
struct cp_wired {
    struct cp_auth *auth;enum cp_wired_state state;uint64_t previous,deadline;
    unsigned repeated,head,count,identified,available,announced,identity_accepted,auth_started;
    unsigned wireless,details,wpa3;size_t wifi_length;unsigned char wifi[256],join[192];size_t join_length;
    unsigned position;size_t plain_length;unsigned char plain[2048]; /* the same identification without the place */
    size_t lengths[QUEUE],ident_length,start_length;
    unsigned char queue[QUEUE][SLOT],ident[2048],start[1024];
};
static int fail(struct cp_wired *w) { w->state=CP_W_FAILED;return -1; }
static int queue(void *context,const unsigned char *p,size_t n)
{ struct cp_wired *w=context;unsigned i;if (!p || !n || n>SLOT || w->count==QUEUE) return fail(w);i=(w->head+w->count)%QUEUE;memcpy(w->queue[i],p,n);w->lengths[i]=n;++w->count;return 0; }
static int param(unsigned char *out,size_t cap,size_t *used,unsigned id,const void *data,size_t n)
{ size_t k=mmi_csm_param_encode(out+*used,cap-*used,(uint16_t)id,data,n);if (!k) return -1;*used+=k;return 0; }
static int string(unsigned char *out,size_t cap,size_t *n,unsigned id,const char *s)
{ size_t k;if (!s || !(k=strlen(s)) || k>127) return -1;return param(out,cap,n,id,s,k+1); }
static int frame(struct cp_wired *w,unsigned id,const unsigned char *body,size_t n)
{ unsigned char out[SLOT];size_t k=mmi_csm_encode(out,sizeof(out),(uint16_t)id,body,n);return k?queue(w,out,k):fail(w); }
/* the Wi-Fi details, as answer to the phone (0x5703) and as part of the start message; never logged */
static int wifi_details(struct cp_wired *w,const struct cp_wired_config *c)
{
    unsigned char b=2,ch=(unsigned char)c->channel;size_t n=0,k=0;
    if (!c->ssid || !c->password || strlen(c->ssid)>32 || strlen(c->password)<8 || strlen(c->password)>63 || c->channel<1 || c->channel>165) return -1;
    if (string(w->wifi,sizeof(w->wifi),&n,1,c->ssid) || string(w->wifi,sizeof(w->wifi),&n,2,c->password) || param(w->wifi,sizeof(w->wifi),&n,3,&b,1) || param(w->wifi,sizeof(w->wifi),&n,4,&ch,1)) return -1;
    if (string(w->join,sizeof(w->join),&k,0,c->ssid) || string(w->join,sizeof(w->join),&k,1,c->password) || param(w->join,sizeof(w->join),&k,2,&ch,1)) return -1;
    w->wifi_length=n;w->join_length=k;return 0;
}
static int identification(struct cp_wired *w,const struct cp_wired_config *c,int place)
{
    const char *names[6];unsigned i;unsigned char g[256],b[2],sent[16]={0xaa,1,0xaa,3,0x43,1},received[32]={0xaa,0,0xaa,2,0xaa,4,0xaa,5,0x43,0};size_t n=0,k=0,sn=6,rn=10;
    static const unsigned char gs[]={0xff,0xfb},gr[]={0xff,0xfa,0xff,0xfc},ns[]={0x52,0,0x52,3},nr[]={0x52,1,0x52,2};
    /* place: 1 = the car's place, 2 = directions for the dash */
    if (place&1) { memcpy(sent+sn,gs,2);sn+=2;memcpy(received+rn,gr,4);rn+=4; }
    if (place&2) { memcpy(sent+sn,ns,4);sn+=4;memcpy(received+rn,nr,4);rn+=4; }
    if (c->wireless) { static const unsigned char ws[]={0x57,3},wr[]={0x4e,0x0d,0x4e,0x0e,0x57,2};memcpy(sent+sn,ws,2);sn+=2;memcpy(received+rn,wr,6);rn+=6; }
    names[0]=c->name;names[1]=c->model;names[2]=c->manufacturer;names[3]=c->serial;names[4]=c->firmware;names[5]=c->hardware;
    for (i=0;i<6;++i) if (string(w->ident,sizeof(w->ident),&n,i,names[i])) return -1;
    if (param(w->ident,sizeof(w->ident),&n,6,sent,sn) || param(w->ident,sizeof(w->ident),&n,7,received,rn)) return -1;
    b[0]=c->wireless?0:2;if (param(w->ident,sizeof(w->ident),&n,8,b,1)) return -1;b[0]=0;b[1]=20;
    if (param(w->ident,sizeof(w->ident),&n,9,b,2) || string(w->ident,sizeof(w->ident),&n,12,"en") || string(w->ident,sizeof(w->ident),&n,13,"en")) return -1;
    if (c->wireless) {
        b[0]=b[1]=0;if (param(g,sizeof(g),&k,0,b,2) || string(g,sizeof(g),&k,1,"blue") || param(g,sizeof(g),&k,2,NULL,0) || param(g,sizeof(g),&k,3,c->bluetooth,6) || param(w->ident,sizeof(w->ident),&n,17,g,k)) return -1;
        k=0;b[1]=1;if (param(g,sizeof(g),&k,0,b,2) || string(g,sizeof(g),&k,1,c->ssid) || param(g,sizeof(g),&k,2,NULL,0) || param(g,sizeof(g),&k,4,NULL,0) || param(w->ident,sizeof(w->ident),&n,24,g,k)) return -1;
    } else {
    b[0]=b[1]=0;if (param(g,sizeof(g),&k,0,b,2) || string(g,sizeof(g),&k,1,"USBHostTransport") || param(g,sizeof(g),&k,2,NULL,0)) return -1;
    b[0]=(unsigned char)c->usb_interface;if (param(g,sizeof(g),&k,3,b,1) || param(g,sizeof(g),&k,4,NULL,0) || param(w->ident,sizeof(w->ident),&n,16,g,k)) return -1;
    }
    if ((place&1) && (!(k=gps_carplay_offer(g,sizeof(g))) || param(w->ident,sizeof(w->ident),&n,22,g,k))) return -1;
    if (place&2) { k=0;b[0]=0;b[1]=42;if (param(g,sizeof(g),&k,0,b,2) || string(g,sizeof(g),&k,1,"MMI dash") || param(w->ident,sizeof(w->ident),&n,30,g,k)) return -1; }
    w->ident_length=n;return 0;
}
struct cp_wired *cp_wired_create(const struct cp_wired_config *c,uint64_t now)
{ struct cp_wired *w;if (!c || c->usb_interface>255 || now>UINT64_MAX-30000) return NULL;w=calloc(1,sizeof(*w));if (!w) return NULL;w->state=CP_W_IDENTIFY;w->previous=now;w->deadline=now+30000;if (c->wireless) { w->wireless=1;w->wpa3=(unsigned)c->wpa3;w->deadline=now+90000;if (wifi_details(w,c)) { free(w);return NULL; } }w->auth=cp_auth_create(&c->identity,queue,w);if (w->auth && c->car_position) { if (identification(w,c,0)) { cp_wired_destroy(w);return NULL; }memcpy(w->plain,w->ident,w->ident_length);w->plain_length=w->ident_length;w->position=(unsigned)c->car_position; }if (!w->auth || identification(w,c,c->car_position)) { cp_wired_destroy(w);return NULL; }return w; }
int cp_wired_tick(struct cp_wired *w,uint64_t now)
{ if (!w || w->state==CP_W_FAILED || w->state==CP_W_CLOSED) return -1;if (now<w->previous || (w->state!=CP_W_STARTED && now>=w->deadline)) return fail(w);w->previous=now;if (w->state==CP_W_AUTH && cp_auth_tick(w->auth,now)) return fail(w);return 0; }
static int announce(struct cp_wired *w)
{ if (w->available && w->start_length && !w->announced) { if (frame(w,0x4301,w->start,w->start_length)) return -1;w->announced=1;w->state=CP_W_STARTED; }return 0; }
/* Reuse only the current, already announced endpoint. Never change availability. */
int cp_wired_repeat(struct cp_wired *w)
{
    if (!w || w->state!=CP_W_STARTED || !w->available || !w->announced ||
        w->repeated || w->count || !w->start_length) return 0;
    if (frame(w,0x4301,w->start,w->start_length)) return -1;
    w->repeated=1;
    return 1;
}
int cp_wired_message(struct cp_wired *w,uint16_t id,const unsigned char *body,size_t n,uint64_t now)
{
    size_t o=0,k=0,z=0,alen=0;uint16_t p,j;const unsigned char *v,*a;int rc,seen=0,available=0;
    if (cp_wired_tick(w,now) || (!body && n) || n>65529) return -1;
    if (id==0x1d00) {
        if (n || w->identified || w->state==CP_W_STARTED) return fail(w);
        w->identified=1;return frame(w,0x1d01,w->ident,w->ident_length);
    }
    if (id==0x1d02) {
        if (n || !w->identified || w->identity_accepted) return fail(w);
        w->identity_accepted=1;
        if (!w->auth_started) { if (cp_auth_start(w->auth,now,30000)) return fail(w);w->auth_started=1; }
        w->state=cp_auth_state(w->auth)==CP_AUTH_SUCCEEDED?CP_W_AVAILABLE:CP_W_AUTH;return 0;
    }
    if (id==0x1d03) {
        /* refused: once more without the place, so that this extra can never cost the connection */
        if (!w->position || !w->identified || w->identity_accepted) return fail(w);
        {size_t q=0;const unsigned char *v2;size_t l2;uint16_t p2;printf("iap2_identification=refused items=");while(mmi_csm_param_next(body,n,&q,&p2,&v2,&l2)>0)printf("%u,",(unsigned)p2);puts("");}
        w->position=0;return frame(w,0x1d01,w->plain,w->plain_length);
    }
    if (id>=0xaa00 && id<=0xaa05) {
        if (!w->auth_started) {
            if (id!=0xaa00 || cp_auth_start(w->auth,now,30000)) return fail(w);
            w->auth_started=1;
        }
        if (cp_auth_message(w->auth,id,body,n,now)) return fail(w);
        w->state=cp_auth_state(w->auth)==CP_AUTH_SUCCEEDED?(w->identity_accepted?CP_W_AVAILABLE:CP_W_IDENTIFY):CP_W_AUTH;return 0;
    }
    if (w->wireless && id!=0x4300) {
        /* the phone asks for the network, says that wireless CarPlay is on, names itself, or says things we do not need */
        if ((id==0x5702 || id==0x4e0e) && w->identity_accepted && cp_auth_state(w->auth)==CP_AUTH_SUCCEEDED && w->details<7 && w->count<QUEUE-1) { ++w->details;return frame(w,0x5703,w->wifi,w->wifi_length); }
        return 0;
    }
    if (!w->identity_accepted || cp_auth_state(w->auth)!=CP_AUTH_SUCCEEDED) return fail(w);
    if (id!=0x4300) return fail(w);
    while ((rc=mmi_csm_param_next(body,n,&o,&p,&v,&k))>0) {
        if (p!=w->wireless) continue;if (++seen>1) return fail(w);z=0;
        while ((rc=mmi_csm_param_next(v,k,&z,&j,&a,&alen))>0) {
            if (j==0) { if (available || alen!=1 || a[0]>1) return fail(w);available=a[0]?2:1; }
        }
        if (rc<0) return fail(w);
    }
    if (rc<0 || !seen || !available) return fail(w);w->available=available==2;
    if (!w->available) { w->announced=0;memset(w->queue,0,sizeof(w->queue));w->count=0;w->state=CP_W_AVAILABLE;return 0; }return announce(w);
}
int cp_wired_endpoint(struct cp_wired *w,const char *ip,unsigned port,const unsigned char key[32],const char *version,const char *device_id)
{
    unsigned char body[1024],g[256],b[4],where;char hex[65],address[40];size_t n=0,k=0,len;unsigned i,groups=0,gap=0,digits=0;
    if (!w || !ip || !key || !version || !port || port>65535 || w->state==CP_W_FAILED || w->state==CP_W_CLOSED || w->announced) return -1;
    /* Use the same network device ID as the receiver info response. */
    if (!device_id || strlen(device_id)!=17) return -1;
    for (i=0;i<17;++i) {
        char c=device_id[i];
        if (i%3==2 ? c!=':' : !((c>='0' && c<='9') || (c>='A' && c<='F'))) return -1;
    }
    /* lwIP prints uppercase hex. Validate and publish the same lowercase text. */
    len=strlen(ip);if (len<7 || len>=sizeof address) return -1;
    for (i=0;i<len;++i) {
        char c=ip[i];
        address[i]=(c>='A' && c<='F')?(char)(c+('a'-'A')):c;
    }
    address[len]=0;
    ip=address;
    if (strncmp(ip,"fe80:",5)) return -1;
    for (i=0;i<len;) {
        digits=0;while (i<len && ip[i]!=':') { char c=ip[i++];if (!((c>='0' && c<='9') || (c>='a' && c<='f')) || ++digits>4) return -1; }
        if (!digits || ++groups>8) return -1;
        if (i<len) { ++i;if (i<len && ip[i]==':') { if (gap++) return -1;++i; }else if (i==len) return -1; }
    }
    if (gap?groups>=8:groups!=8) return -1;
    for (i=0;i<32;++i) { hex[2*i]="0123456789abcdef"[key[i]>>4];hex[2*i+1]="0123456789abcdef"[key[i]&15]; }hex[64]=0;
    b[0]=b[1]=0;b[2]=(unsigned char)(port>>8);b[3]=(unsigned char)port;
    where=0;if (w->wireless) { memcpy(g,w->join,w->join_length);k=w->join_length;where=1; }
    if (string(g,sizeof(g),&k,w->wireless?3:0,ip) || (w->wireless && w->wpa3 && (b[0]=(unsigned char)w->wpa3,param(g,sizeof(g),&k,4,b,1)|(b[0]=0))) || param(body,sizeof(body),&n,where,g,k) || param(body,sizeof(body),&n,2,b,4) || string(body,sizeof(body),&n,3,device_id) || string(body,sizeof(body),&n,4,hex) || string(body,sizeof(body),&n,5,version)) return -1;
    memcpy(w->start,body,n);w->start_length=n;return announce(w);
}
int cp_wired_take(struct cp_wired *w,const unsigned char **out,size_t *n)
{ if (!w || !out || !n || w->state==CP_W_FAILED || w->state==CP_W_CLOSED) return -1;if (!w->count) return 0;*out=w->queue[w->head];*n=w->lengths[w->head];return 1; }
int cp_wired_consume(struct cp_wired *w)
{ if (!w || !w->count || w->state==CP_W_FAILED || w->state==CP_W_CLOSED) return -1;memset(w->queue[w->head],0,w->lengths[w->head]);w->head=(w->head+1)%QUEUE;--w->count;return 0; }
int cp_wired_position(const struct cp_wired *w) { return w && w->position && w->identity_accepted; }
enum cp_wired_state cp_wired_state(const struct cp_wired *w) { return w?w->state:CP_W_FAILED; }
void cp_wired_close(struct cp_wired *w) { if (w) { cp_auth_cancel(w->auth);memset(w->queue,0,sizeof(w->queue));w->count=0;w->state=CP_W_CLOSED; } }
void cp_wired_destroy(struct cp_wired *w) { if (w) { cp_auth_destroy(w->auth);memset(w,0,sizeof(*w));free(w); } }
