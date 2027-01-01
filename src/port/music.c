/* SPDX-License-Identifier: GPL-3.0-only. Wired LPCM both ways.
 * Interoperability reference: nbt-android-auto src/carplay/cp_audio.c and
 * cp_airplay.c (RTP framing and format bits). */
#ifdef MMI_WIRELESS_SOUND
#include "sound_codec.h"
#include <time.h>
#endif
#include "music.h"
#include "projection.h"
#include "pcm_output.h"
#include "oem_player.h"
#include "mic.h"
#include "lwip/udp.h"
#include "monocypher.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* Over the air the iPhone sends music in bursts, up to 0.6 s apart (31 Dec): room for 3 s. On the cable as before. */
#ifdef MMI_WIRELESS_SOUND
#include "air_hold.h"
#define MUSIC_ROOM 524288
#else
#define MUSIC_ROOM 65536
#endif
struct mmi_music {
    struct netif *net;
    ip6_addr_t peer;
    struct mmi_music *alt;      /* spoken directions: a second stream beside the music */
    unsigned type;
    struct udp_pcb *data,*control;
    struct cp_airplay *session;
    struct pcm_output *pcm;
    uint64_t id;
    unsigned char key[32],packet[4096],samples[8192],queue[MUSIC_ROOM];
    unsigned mono,codec,fragment,offset,queued,remaining,received,dropped,written,lost;
    unsigned last,rate,failed,retries,overruns;uint64_t retry_at,opened;
    /* since the last health line */
    uint64_t said;unsigned was_received,was_lost,was_overruns,was_dropped,was_written,queue_max,level_min,level_max;
    /* our microphone to the phone: the same framing, the other way */
    struct mmi_mic *mic;unsigned mic_port,mic_frames,mic_sent,mic_failed;unsigned short mic_seq;
    uint32_t mic_time;unsigned mic_ticks; /* how far one piece moves the clock */unsigned char mic_key[32];
#ifdef MMI_WIRELESS_SOUND
    struct mmi_snd *unpack;struct mmi_voice *pack;unsigned bad,gap_max,ran_dry,quiet,cut;struct timespec came;struct air_hold hold;
#endif
};

/* Everything the phone may want to play, all of it as plain samples at the
 * mixer's own rates: bits 10/11 = 44.1 kHz mono/stereo, 14/15 = 48 kHz.
 * A microphone is named too: the iPhone sent music with it named (2026-12-26).
 * It is sent when the phone asks for it (calls and Siri), see mic.c.
 * MMI_AUDIO_OFFER=1 leaves it out. */
#define PCM_OUT 0xcc00
#define PCM_MIC 0x4400
/* Wireless only: compressed stereo music (AAC-LC), bits 22/23 = 44.1/48 kHz, on a stream of its own (type 102). */
#define AAC_OUT 0xc00000
/* Over Wi-Fi the iPhone throws the whole list away ("Error in creating formats for type 100 / telephony") unless speech may
 * also be compressed: Opus, bits 28-30. playport offers it too. */
#define OPUS 0x70000000
static int speech_kind(const char *n){return strcmp(n,"compatibility")&&strcmp(n,"media");}
int mmi_music_offer_aac;void (*mmi_music_aac)(unsigned rate,const unsigned char *,size_t);
static int offer_mic(void){const char *e=getenv("MMI_AUDIO_OFFER");return !e||strcmp(e,"1");}
int mmi_music_formats(struct cp_plist *p)
{
    static const struct { int type,mic; const char *name; } f[]={
        {100,1,"compatibility"},{101,0,"compatibility"},{100,1,"default"},{100,0,"alert"},{100,0,"media"},
        {100,1,"telephony"},{100,1,"speechRecognition"},{101,0,"default"}};
    static const struct { int type; const char *name; } l[]={
        {100,NULL},{100,"default"},{100,"media"},{100,"telephony"},{100,"speechRecognition"},{100,"alert"},
        {101,NULL},{101,"default"}};
    int a,d;unsigned i;
    if((a=cp_plist_put(p,0,"audioLatencies",CP_P_ARRAY,NULL,0,0))<0)return -1;
    for(i=0;i<sizeof l/sizeof *l;i++){
        d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0);
        if(d<0||cp_plist_put(p,d,"type",CP_P_UINT,NULL,0,l[i].type)<0||
           cp_plist_put(p,d,"inputLatencyMicros",CP_P_UINT,NULL,0,0)<0||
           cp_plist_put(p,d,"outputLatencyMicros",CP_P_UINT,NULL,0,0)<0||
           (l[i].name&&cp_plist_put(p,d,"audioType",CP_P_STRING,l[i].name,strlen(l[i].name),0)<0))return -1;
    }
    for(i=0;mmi_music_offer_aac&&i<2;i++){
        d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0);
        if(d<0||cp_plist_put(p,d,"type",CP_P_UINT,NULL,0,102)<0||cp_plist_put(p,d,"audioType",CP_P_STRING,i?"media":"default",i?5:7,0)<0||
           cp_plist_put(p,d,"inputLatencyMicros",CP_P_UINT,NULL,0,0)<0||cp_plist_put(p,d,"outputLatencyMicros",CP_P_UINT,NULL,0,0)<0)return -1;
    }
    if((a=cp_plist_put(p,0,"audioFormats",CP_P_ARRAY,NULL,0,0))<0)return -1;
    for(i=0;i<sizeof f/sizeof *f;i++){
        d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0);
        if(d<0||cp_plist_put(p,d,"type",CP_P_UINT,NULL,0,f[i].type)<0||
           cp_plist_put(p,d,"audioType",CP_P_STRING,f[i].name,strlen(f[i].name),0)<0||
           cp_plist_put(p,d,"audioOutputFormats",CP_P_UINT,NULL,0,!mmi_music_offer_aac?PCM_OUT:
               speech_kind(f[i].name)?PCM_OUT|OPUS:PCM_OUT)<0||
           (f[i].mic&&offer_mic()&&cp_plist_put(p,d,"audioInputFormats",CP_P_UINT,NULL,0,!mmi_music_offer_aac?PCM_MIC:speech_kind(f[i].name)?PCM_MIC|OPUS:PCM_MIC)<0))return -1;
    }
    if(mmi_music_offer_aac){
        d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0);
        if(d<0||cp_plist_put(p,d,"type",CP_P_UINT,NULL,0,102)<0||cp_plist_put(p,d,"audioType",CP_P_STRING,"media",5,0)<0||
           cp_plist_put(p,d,"audioOutputFormats",CP_P_UINT,NULL,0,AAC_OUT)<0)return -1;
        puts("audio_offer_compressed=aac_lc");
    }
    printf("audio_offer=%s\n",offer_mic()?"with_microphone_entry":"playback_only");
    return 0;
}

struct mmi_music *mmi_music_create(struct netif *net,const ip6_addr_t *peer)
{
    struct mmi_music *m=calloc(1,sizeof *m);
    if (m) {
        m->net=net; m->peer=*peer; m->type=100;
        m->alt=calloc(1,sizeof *m);
        if (!m->alt) { free(m);return NULL; }
        m->alt->net=net; m->alt->peer=*peer; m->alt->type=101;
        m->alt->alt=calloc(1,sizeof *m);
        if (!m->alt->alt) { free(m->alt);free(m);return NULL; }
        m->alt->alt->net=net; m->alt->alt->peer=*peer; m->alt->alt->type=102;
    }
    return m;
}

static void stop_one(struct mmi_music *);
#ifdef MMI_WIRELESS_SOUND
static int queue_samples(struct mmi_music *m,const void *b,unsigned n)
{
    if (n>sizeof m->queue-m->queued) { m->overruns++;return -1; }
    if (m->offset+m->queued+n>sizeof m->queue) { memmove(m->queue,m->queue+m->offset,m->queued);m->offset=0; }
    memcpy(m->queue+m->offset+m->queued,b,n);m->queued+=n;
    if (m->queued>m->queue_max) m->queue_max=m->queued;
    return 0;
}
#endif
static int receive_pcm(struct mmi_music *m,const unsigned char *p,unsigned n)
{
    unsigned seq,i,tail;
    unsigned char nonce[12]={0};
    crypto_aead_ctx cipher;
    int rc;
    if (n<=36 || n>sizeof m->packet || (!m->codec&&(n-36)%(m->mono?2:4)) || p[0]!=0x80) return -1;
    seq=((unsigned)p[2]<<8)|p[3];
    if (m->received && ((seq-m->last-1)&65535u)>=32768u) return -1;
    memcpy(nonce+4,p+n-8,8);
    crypto_aead_init_ietf(&cipher,m->key,nonce);
    rc=crypto_aead_read(&cipher,m->samples,p+n-24,p+4,8,p+12,n-36);
    crypto_wipe(&cipher,sizeof cipher);
    if (rc) return -1;
    if(m->received)m->lost+=(seq-m->last-1)&65535u;
    m->last=seq;
    if (!m->received++) printf("wired_music=first_valid_rtp stream=%u rate=%u mono=%u bytes=%u\n",m->type,m->rate,m->mono,n);
    n-=36;
    if (m->codec) {
        if (m->codec==1 && mmi_music_aac) mmi_music_aac(m->rate,m->samples,n);
#ifdef MMI_WIRELESS_SOUND
        {   struct timespec t;long g;clock_gettime(CLOCK_MONOTONIC,&t);g=(long)(t.tv_sec-m->came.tv_sec)*1000+(t.tv_nsec-m->came.tv_nsec)/1000000;
            if (m->came.tv_sec && g>(long)m->gap_max) m->gap_max=(unsigned)g;
            m->came=t; }
        {   static short out[2*MMI_SND_FRAMES];int k=mmi_snd_decode(m->unpack,m->samples,n,out);
            if (k<0) { if (!m->bad++) puts("wireless_sound=bad_packet");return -1; }
            return k?queue_samples(m,out,(unsigned)k*4):0; }
#endif
        return 0;
    }
    if (m->mono) {                      /* same sample left and right */
        for (i=n;i>=2;i-=2) {
            unsigned char hi=m->samples[i-2],lo=m->samples[i-1];
            m->samples[2*i-4]=m->samples[2*i-2]=hi;m->samples[2*i-3]=m->samples[2*i-1]=lo;
        }
        n*=2;
    }
    if (n>sizeof m->queue-m->queued){m->overruns++;return -1;}
    if (m->offset+m->queued+n>sizeof m->queue) {
        memmove(m->queue,m->queue+m->offset,m->queued);
        m->offset=0;
    }
    tail=m->offset+m->queued;
    for (i=0;i<n;i+=2) {
        m->queue[tail+i]=m->samples[i+1];
        m->queue[tail+i+1]=m->samples[i];
    }
    m->queued+=n;
    if (m->queued>m->queue_max) m->queue_max=m->queued;
    return 0;
}

static void datagram(void *v,struct udp_pcb *pcb,struct pbuf *p,const ip_addr_t *addr,u16_t port)
{
    struct mmi_music *m=v;
    (void)port;
    if (!p) return;
    if (m->data==pcb && !m->failed && IP_IS_V6(addr) && ip6_addr_cmp(ip_2_ip6(addr),&m->peer) &&
        cp_airplay_playing(m->session)) {
        if (p->tot_len>sizeof m->packet ||
            pbuf_copy_partial(p,m->packet,p->tot_len,0)!=p->tot_len ||
            receive_pcm(m,m->packet,p->tot_len)) m->dropped++;
    }
    pbuf_free(p);
}

static struct udp_pcb *listen_music(struct mmi_music *m)
{
    struct udp_pcb *pcb=udp_new_ip_type(IPADDR_TYPE_V6);
    ip_addr_t local;
    if (!pcb) return NULL;
    ip_addr_copy_from_ip6(local,*netif_ip6_addr(m->net,0));
    udp_bind_netif(pcb,m->net);
    if (udp_bind(pcb,&local,0)!=ERR_OK || !pcb->local_port) {
        udp_remove(pcb);
        return NULL;
    }
    udp_recv(pcb,datagram,m);
    return pcb;
}

void mmi_music_stop(struct mmi_music *m)
{
    if (!m) return;
    if (m->alt) mmi_music_stop(m->alt);
    stop_one(m);
}
void mmi_music_stop_type(struct mmi_music *m,unsigned type)
{
    if (m) stop_one(type==102?m->alt->alt:type==101?m->alt:m);
}
/* The radio and we use the same output; the last one to open it is heard. While the driver has chosen
 * RADIO or MEDIA the output is Audi's: closed here, nothing sent, until CarPlay is on screen again. */
static int away;static uint64_t heard;
void mmi_music_away(int on){if(away!=on)printf("sound=%s\n",on?"left_to_the_mmi":"ours");away=on;}
int mmi_music_playing(uint64_t now){return heard&&now-heard<700;}
static void stop_one(struct mmi_music *m)
{
    if (m->data) {
        printf("wired_music=stop valid=%u dropped=%u overruns=%u lost_in_transit=%u submitted_bytes=%u\n",
               m->received,m->dropped,m->overruns,m->lost,m->written);
        printf("audio_output retries=%u overrun=%u failed=%u\n",m->retries,m->overruns,m->failed);
        udp_remove(m->data);
    }
    if (m->control) udp_remove(m->control);
    if (m->mic_port) printf("microphone_stream=stop sent=%u failed=%u\n",m->mic_sent,m->mic_failed);
    mmi_mic_close(m->mic);
#ifdef MMI_WIRELESS_SOUND
    if (m->codec) printf("wireless_sound=stop codec=%u bad=%u\n",m->codec,m->bad);
    mmi_snd_close(m->unpack);mmi_voice_close(m->pack);
#endif
    pcm_close_media(m->pcm);
    crypto_wipe(&m->data,sizeof *m - offsetof(struct mmi_music,data));
}

void mmi_music_destroy(struct mmi_music *m)
{
    if (!m) return;
    mmi_music_stop(m);
    free(m->alt->alt);
    free(m->alt);
    free(m);
}

/* The phone names the port it listens on when it wants to hear the car. */
static void mic_plan(struct mmi_music *m,const struct cp_plist *p,int stream,int use)
{
    int port=cp_plist_find(p,stream,"dataPort"),in=cp_plist_find(p,stream,"input"),frames=cp_plist_find(p,stream,"framesPerPacket");
    size_t k=0;const unsigned char *b=cp_plist_bytes(p,use,&k);unsigned width=m->mono?2:4;
    int talk=b&&((k==9&&!memcmp(b,"telephony",9))||(k==17&&!memcmp(b,"speechRecognition",17)));
    unsigned n=port>=0&&p->nodes[port].kind==CP_P_UINT&&p->nodes[port].integer<65536?(unsigned)p->nodes[port].integer:0;
    int wanted=in>=0&&p->nodes[in].integer;
    printf("microphone_stream=plan phone_port=%u input_key=%d input=%d talk=%d frames=%ld\n",n,in>=0,wanted,talk,
           frames>=0?(long)p->nodes[frames].integer:-1L);
    if (m->type!=100 || !n || !(wanted||talk) || !offer_mic()) return;
    if (cp_airplay_stream_key(m->session,m->id,0,m->mic_key)) return;
#ifdef MMI_WIRELESS_SOUND
    if (m->codec==2) {
        if (!(m->pack=mmi_voice_open())) { puts("microphone_stream=no_packer");return; }
        {/* the phone counts speech at the rate of the format it chose (bits 28-30: 16, 24, 48 kHz), not at Opus' own 48 kHz */
         int f=cp_plist_find(p,stream,"audioFormat");uint64_t x=f>=0&&p->nodes[f].kind==CP_P_UINT?(uint64_t)p->nodes[f].integer:0;
         m->mic_ticks=x&0x10000000u?MMI_VOICE_TICKS/3:x&0x20000000u?MMI_VOICE_TICKS/2:MMI_VOICE_TICKS;
         printf("microphone_stream=clock ticks=%u\n",m->mic_ticks);}
        m->mic_frames=MMI_VOICE_TICKS;m->mic_port=n;return;
    }
#endif
    m->mic_frames=frames>=0&&p->nodes[frames].integer>=64&&p->nodes[frames].integer*width<=1408?(unsigned)p->nodes[frames].integer:1408/width;
    m->mic_ticks=m->mic_frames;m->mic_port=n;
}
static void mic_step(struct mmi_music *m)
{
    short in[704];unsigned char pkt[1408+36],plain[1408],nonce[12];unsigned i,n,k,turns;crypto_aead_ctx c;
    if (!m->mic_port) return;
#ifdef MMI_WIRELESS_SOUND
    if (m->codec==2 && !m->mic) { m->mic=mmi_mic_open(MMI_VOICE_RATE);if (!m->mic) { m->mic_port=0;return; } }
#endif
    if (!m->mic) { m->mic=mmi_mic_open(m->rate);if (!m->mic) { m->mic_port=0;return; } }
    for (turns=0;turns<8 && mmi_mic_take(m->mic,in,m->codec==2?m->mic_frames/3:m->mic_frames);turns++) {
        struct pbuf *b;ip_addr_t to;err_t rc=ERR_MEM;
#ifdef MMI_WIRELESS_SOUND
        if (m->codec==2) { int k=mmi_voice_pack(m->pack,in,plain,sizeof plain);if (k<0) { m->mic_failed++;continue; }n=(unsigned)k; }
        else
#endif
        for (i=n=0;i<m->mic_frames;i++) for (k=0;k<(m->mono?1u:2u);k++) {
            plain[n++]=(unsigned char)((unsigned short)in[i]>>8);plain[n++]=(unsigned char)in[i];
        }
        memset(pkt,0,12);pkt[0]=0x80;pkt[1]=100;
        pkt[2]=(unsigned char)(m->mic_seq>>8);pkt[3]=(unsigned char)m->mic_seq;
        for (i=0;i<4;i++) pkt[4+i]=(unsigned char)(m->mic_time>>(24-8*i));
        memset(nonce,0,12);for (i=0;i<4;i++) nonce[4+i]=(unsigned char)(m->mic_sent>>(8*i));
        crypto_aead_init_ietf(&c,m->mic_key,nonce);
        crypto_aead_write(&c,pkt+12,pkt+12+n,pkt+4,8,plain,n);crypto_wipe(&c,sizeof c);
        memcpy(pkt+28+n,nonce+4,8);
        ip_addr_copy_from_ip6(to,m->peer);
        b=pbuf_alloc(PBUF_TRANSPORT,(u16_t)(n+36),PBUF_RAM);
        if (b) { if (pbuf_take(b,pkt,(u16_t)(n+36))==ERR_OK) rc=udp_sendto_if(m->data,b,&to,(u16_t)m->mic_port,m->net);pbuf_free(b); }
        if (rc!=ERR_OK) m->mic_failed++;
        if (!m->mic_sent++) printf("microphone_stream=first_packet frames=%u stereo=%d rc=%d\n",m->mic_frames,!m->mono,rc);
        m->mic_seq++;m->mic_time+=m->mic_ticks;
    }
}

int mmi_music_setup(struct mmi_music *m,struct cp_airplay *session,const struct cp_plist *p,
                    int stream,struct cp_plist *reply,int array)
{
    int id=cp_plist_find(p,stream,"streamConnectionID");
    int fmt=cp_plist_find(p,stream,"audioFormat");
    int item;
    unsigned rate,mono;
    uint64_t format;
    int kind=cp_plist_find(p,stream,"type"),use=cp_plist_find(p,stream,"audioType");
    if (m && kind>=0 && p->nodes[kind].integer==101) m=m->alt;
    if (m && kind>=0 && p->nodes[kind].integer==102) m=m->alt->alt;
    if (!m || id<0 || fmt<0 || !projection_id(p,id) || p->nodes[fmt].kind!=CP_P_UINT) return 1;
    format=p->nodes[fmt].integer;
    {   /* what the phone chose; the names are Apple's own categories */
        size_t k=0;const unsigned char *b=cp_plist_bytes(p,use,&k);
        printf("wired_music=requested stream=%u use=%.*s format=0x%lx input=%d\n",m->type,b&&k<=32?(int)k:0,b?(const char *)b:"",
               (unsigned long)format,cp_plist_find(p,stream,"input")>=0);
    }
    unsigned codec=0;
    rate=format==0x400||format==0x800?44100:48000;mono=format==0x400||format==0x4000;
    if (m->type==102 && (format==0x400000 || format==0x800000)) { rate=format==0x400000?44100:48000;codec=1; }
    else if (mmi_music_offer_aac && m->type!=102 && (format==0x10000000 || format==0x20000000 || format==0x40000000)) codec=2;
    else if (m->type==102 || (format!=0x400 && format!=0x800 && format!=0x4000 && format!=0x8000)) {
        printf("wired_music=unsupported format=%lu\n",(unsigned long)format);
        return 1;
    }
    if (m->data && (m->id!=p->nodes[id].integer || m->rate!=rate || m->mono!=mono || m->codec!=codec))
        stop_one(m);
    if (!m->data) {
        m->session=session;
        m->rate=rate;m->mono=mono;m->codec=codec;
#ifdef MMI_WIRELESS_SOUND
        if (codec && !(m->unpack=mmi_snd_open(codec==1?MMI_SND_AAC:MMI_SND_OPUS,rate))) { puts("wireless_sound=no_unpacker");goto unavailable; }
#endif

        m->id=p->nodes[id].integer;
        if (cp_airplay_stream_key(session,m->id,1,m->key)) goto unavailable;
        mic_plan(m,p,stream,use);
        m->data=listen_music(m);
        m->control=listen_music(m);
        if (!m->data || !m->control) goto unavailable;
    }
    item=cp_plist_add(reply,array,CP_P_DICT,NULL,0,0);
    if (item<0 || cp_plist_put(reply,item,"type",CP_P_UINT,NULL,0,m->type)<0 ||
        cp_plist_put(reply,item,"streamConnectionID",p->nodes[id].kind,NULL,0,m->id)<0 ||
        cp_plist_put(reply,item,"dataPort",CP_P_UINT,NULL,0,m->data->local_port)<0 ||
        cp_plist_put(reply,item,"controlPort",CP_P_UINT,NULL,0,m->control->local_port)<0) return -1;
    printf("wired_music=bound rate=%u data=%u control=%u\n",m->rate,m->data->local_port,m->control->local_port);
    return 0;
unavailable:
    stop_one(m);
    puts("wired_music=unavailable");
    return 1;
}

static void pcm_retry(struct mmi_music *m,uint64_t now){
 pcm_close_media(m->pcm);m->pcm=NULL;
 m->offset=m->queued=m->remaining=0;
 /* The radio or a warning may take the output for a while, more than once in a
  * drive: count afresh after 15 good seconds, and never stop trying. */
 if(m->opened&&now-m->opened>=15000)m->retries=0;
 m->opened=0;
 if(m->retries<4&&++m->retries<4){m->retry_at=now+300;puts("wired_music=retry");}
 else{m->retry_at=now+5000;puts("wired_music=retry_slow");}
}
/* every five seconds while a stream is open, so that a loss is seen when it happens.
 * mixer_ms: how much sound was waiting for the MMI's mixer; near 0 is a gap to hear. */
static void music_health(struct mmi_music *m,uint64_t now)
{
    if (m->pcm) {
        unsigned l=pcm_level_media(m->pcm);
        if (l<m->level_min) m->level_min=l;
        if (l>m->level_max) m->level_max=l;
    }
    if (!m->said) { m->said=now;m->level_min=~0u;return; }
    if (now-m->said<5000) return;
    if (m->received!=m->was_received || m->written!=m->was_written)
        printf("audio_health stream=%u ms=%u packets=%u lost=%u overruns=%u dropped=%u written=%u queue_max=%u mixer_ms_min=%u mixer_ms_max=%u retries=%u mixer=%d\n",
               m->type,(unsigned)(now-m->said),m->received-m->was_received,m->lost-m->was_lost,m->overruns-m->was_overruns,m->dropped-m->was_dropped,
               m->written-m->was_written,m->queue_max,m->level_min==~0u?0:m->level_min/(m->rate/250),m->level_max/(m->rate/250),m->retries,m->pcm!=NULL);
#ifdef MMI_WIRELESS_SOUND
    if (m->codec) { printf("wireless_sound=health stream=%u codec=%u longest_gap_ms=%u bad=%u ran_dry=%u quiet_ms=%u cut_ms=%u\n",m->type,m->codec,m->gap_max,m->bad,m->ran_dry,m->quiet,m->cut);m->gap_max=0; }
#endif
    m->said=now;m->was_received=m->received;m->was_lost=m->lost;m->was_overruns=m->overruns;m->was_dropped=m->dropped;m->was_written=m->written;
    m->queue_max=m->queued;m->level_min=~0u;m->level_max=0;
}
#ifdef MMI_WIRELESS_SOUND
static void quiet_air(struct mmi_music *m){unsigned n=pcm_idle_air(m->pcm);if(n){m->ran_dry++;m->quiet+=n/(m->rate/250);}}
#endif
void mmi_music_step(struct mmi_music *m,uint64_t now)
{
    unsigned i;
    int rc;
    if (m && m->alt) { mmi_music_step(m->alt,now);player_reap(); }
    if (!m || !m->data || m->failed) return;
    music_health(m,now);
    if (!cp_airplay_playing(m->session)) {
        if(m->pcm){pcm_close_media(m->pcm);m->pcm=NULL;}
        m->offset=m->queued=m->remaining=0;
        return;
    }
    mic_step(m);
    if(m->queued>=64&&!away){unsigned k;for(k=0;k<64;k+=4)if(m->queue[m->offset+k]|m->queue[m->offset+k+1]){heard=now;break;}}
    if(away){
        if(m->pcm){pcm_close_media(m->pcm);m->pcm=NULL;}
        m->offset=m->queued=m->remaining=0;m->retry_at=0;return;
    }
    if(now<m->retry_at){m->queued=m->offset=0;return;}
#ifdef MMI_WIRELESS_SOUND
    if(m->codec&&m->queued<(m->pcm?m->fragment:1)&&!m->remaining){quiet_air(m);return;}
#endif
    if(!m->queued){pcm_idle_media(m->pcm);return;}
#ifdef MMI_WIRELESS_SOUND
    if (m->codec) {   /* packed sound comes over the air only */
        unsigned ms=m->rate/250,music=m->codec==1,wait=m->queued/ms+(m->pcm?pcm_level_media(m->pcm)/ms:0),most=music?2200:800,keep=music?900:300;
        /* after a long stall: catch up, or the sound stays late for good. A talk must not lag. */
        if (wait>most && !m->remaining) {
            unsigned cut=(wait-keep)*ms;if (cut>m->queued) cut=m->queued&~3u;
            m->offset+=cut;m->queued-=cut;m->cut+=cut/ms;if (m->queued<m->fragment) return;
        }
        if (!m->pcm && m->hold.playing) { m->hold.playing=0;m->hold.since=0; } /* opened anew: the whole reserve again */
        if (!air_may_play(&m->hold,m->queued/ms,music?1050:100,music?1200:150,now)) return;
        if (m->pcm && pcm_level_media(m->pcm)>600*ms) { if (pcm_dead_media(m->pcm)) pcm_retry(m,now);return; } /* the rest stays with us, where it can still be cut */
    }
#endif
    if (!m->pcm) {
        m->pcm=pcm_open_media(m->rate,&m->fragment);
        if (!m->pcm) { pcm_retry(m,now);return; }
        m->opened=now;
    }
    for (i=0;i<32;i++) {
        if (!m->remaining) {
            if (m->queued<m->fragment) {
#ifdef MMI_WIRELESS_SOUND
                if (m->codec) { quiet_air(m);break; }
#endif
                pcm_idle_media(m->pcm);break;
            }
            m->remaining=m->fragment;
        }
        rc=pcm_write_media(m->pcm,m->queue+m->offset,m->remaining);
        if (!rc) break;
        if (rc<0 || (unsigned)rc>m->remaining) {
            pcm_retry(m,now);
            break;
        }
        if (!m->written) puts("wired_music=first_pcm_write");
        m->written+=rc;
        m->offset+=rc;
        m->queued-=rc;
        m->remaining-=rc;
    }
}
