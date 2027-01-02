/* SPDX-License-Identifier: GPL-3.0-only
 * CarPlay pictures with FFmpeg's H.264 decoder (LGPL-2.1+, built C only, see third_party/ffmpeg).
 * Same interface as h264.c (libavc) and the same pictures, in about half the time on the MMI's processor.
 * Each picture is decoded straight into one I420 block; smaller ones are enlarged when drawn. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <libavcodec/avcodec.h>
#include <malloc.h>
#include "cp_h264.h"
#include "h264sw.h"
#define MOST 131072u
struct cp_h264{
 AVCodecContext *c;AVFrame *f;AVPacket *p;AVBufferPool *pool;unsigned pool_size;
 cp_h264_output out;void *ctx;
 unsigned width,height,frames,configured,failed;
 /* the faster decoder, tried first; its memory lives until the last picture on its way to the screen is let go */
 H264 *sw;AVBufferRef *sw_mem;unsigned char *in,head[2048];size_t head_size;unsigned serial,sw_frames;
};
static int sw_refused; /* it could not read this phone's video: FFmpeg from now on */
static int size_ok(int w,int h){return (w==800&&h==480)||(w==720&&h==432)||(w==640&&h==384);}
/* one block per picture: Y, then U, then V, with no gaps (what the drawing code reads) */
static int picture_memory(AVCodecContext *c,AVFrame *f,int flags){
 struct cp_h264 *d=c->opaque;unsigned px;(void)flags;
 if(!size_ok(f->width,f->height)||(f->format!=AV_PIX_FMT_YUV420P&&f->format!=AV_PIX_FMT_YUVJ420P)){
  fprintf(stderr,"decode_picture_refused size=%dx%d format=%d\n",f->width,f->height,f->format);return AVERROR(EINVAL);}
 px=(unsigned)f->width*(unsigned)f->height;
 if(!d->pool||d->pool_size!=px){av_buffer_pool_uninit(&d->pool);d->pool=av_buffer_pool_init(px*3/2+64,NULL);d->pool_size=px;}
 if(!d->pool||!(f->buf[0]=av_buffer_pool_get(d->pool)))return AVERROR(ENOMEM);
 f->data[0]=f->buf[0]->data;f->data[1]=f->data[0]+px;f->data[2]=f->data[1]+px/4;
 f->linesize[0]=f->width;f->linesize[1]=f->linesize[2]=f->width/2;f->extended_data=f->data;
 return 0;
}
void cp_h264_flatten(const struct cp_h264_picture *p,unsigned char *o){
 unsigned y,w=p->width,h=p->height,k;
 if(!p->stride){memcpy(o,p->i420,w*h*3/2);return;}
 for(y=0;y<h;y++,o+=w)memcpy(o,p->i420+y*p->stride,w);
 for(k=0;k<2;k++)for(y=0;y<h/2;y++,o+=w/2)memcpy(o,(k?p->v:p->u)+y*p->cstride,w/2);
}
static void mem_free(void *o,uint8_t *x){(void)o;free(x);}
struct lent{AVBufferRef *mem;H264Pic *pic;};
static void lent_back(void *o,uint8_t *x){struct lent *l=o;(void)x;--l->pic->hold;av_buffer_unref(&l->mem);free(l);}
static AVBufferRef *lend(struct cp_h264 *d,H264Pic *p){
 struct lent *l=malloc(sizeof *l);AVBufferRef *b;
 if(!l)return NULL;
 l->pic=p;
 if(!(l->mem=av_buffer_ref(d->sw_mem))){free(l);return NULL;}
 b=av_buffer_create(p->y,(size_t)p->w*p->h*3/2,lent_back,l,AV_BUFFER_FLAG_READONLY);
 if(!b){av_buffer_unref(&l->mem);free(l);return NULL;}
 ++p->hold;return b;
}
/* next 00 00 01 at or after i; n if there is none */
static size_t start_code(const unsigned char *s,size_t i,size_t n){
 for(;i+3<=n;){if(s[i+2]>1)i+=3;else if(!s[i]&&!s[i+1]&&s[i+2]==1)return i;else i++;}
 return n;
}
/* every unit of one Annex B block. 1 a picture came out, 0 none, below 0 not readable */
static int sw_units(struct cp_h264 *d,const unsigned char *s,size_t n){
 size_t i=start_code(s,0,n);int got=0;
 while(i<n){
  size_t a=i+3,b=start_code(s,a,n);int rc;
  i=b;if(b<n&&b>a&&!s[b-1])b--;
  if(b<=a)continue;
  rc=h264_nal(d->sw,s+a,(int)(b-a));
  if(rc<0)return rc;
  if(rc>0)got++;
 }
 return got>1?-100:got;
}
static void sw_end(struct cp_h264 *d){
 if(d->sw)fprintf(stderr,"fast_decoder_frames=%u mended=%u\n",d->sw_frames,h264_mended(d->sw));
 d->sw=NULL;av_buffer_unref(&d->sw_mem);free(d->in);d->in=NULL;
}
static int sw_start(struct cp_h264 *d,const unsigned char *s,size_t n){
 static unsigned serial;const char *e=getenv("MMI_DECODER");unsigned size=h264_need(800,480);unsigned char *m;int rc;
 if(sw_refused||(e&&!strcmp(e,"ffmpeg")))return -1;
 m=memalign(32,size);if(!m)return -1;
 d->sw_mem=av_buffer_create(m,size,mem_free,NULL,0);if(!d->sw_mem){free(m);return -1;}
 d->in=memalign(32,MOST+8192);d->sw=d->in?h264_open(m,800,480):NULL;d->serial=++serial;d->sw_frames=0;
 if(!d->sw){sw_end(d);return -1;}
 memset(d->in,0,MOST+8192);memcpy(d->in,s,n);rc=sw_units(d,d->in,n);
 if(rc){fprintf(stderr,"fast_decoder=refused_head rc=%d\n",rc);sw_end(d);return -1;}
 return 0;
}
static void end(struct cp_h264 *d){
 sw_end(d);
 if(d->c){fprintf(stderr,"decoder_frames=%u\n",d->frames);avcodec_free_context(&d->c);}
 av_buffer_pool_uninit(&d->pool);
}
struct cp_h264 *cp_h264_create(cp_h264_output out,void *ctx){
 struct cp_h264 *d=calloc(1,sizeof *d);if(!d)return NULL;
 d->out=out;d->ctx=ctx;d->f=av_frame_alloc();d->p=av_packet_alloc();
 if(!d->f||!d->p){cp_h264_destroy(d);return NULL;}
 return d;
}
void cp_h264_destroy(struct cp_h264 *d){if(d){av_frame_free(&d->f);av_packet_free(&d->p);end(d);free(d);}}
/* libavc borrowed the caller's buffer for its output; this decoder has its own pictures */
int cp_h264_workspace(struct cp_h264 *d,unsigned char *b,size_t size){(void)size;return d&&b&&!d->c?0:-1;}
static void keep(const unsigned char *s,size_t n,int flush){
 /* MMI_SAVE_VIDEO=file keeps the phone's video as it arrives (at most 24 MB), for tests at the desk */
 static FILE *k;static int asked;static unsigned long kept;
 if(!asked){const char *e=getenv("MMI_SAVE_VIDEO");asked=1;if(e&&*e)k=fopen(e,"wb");if(k)fprintf(stderr,"video_saved_to=%s\n",e);}
 if(k&&kept+n<=24u*1024*1024){fwrite(s,1,n,k);kept+=n;if(flush)fflush(k);}
}
static unsigned long long dec_now(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (unsigned long long)t.tv_sec*1000000000ull+(unsigned long long)t.tv_nsec;}
/* The calling thread's own processor time. decode_ms is taken by the clock, so on the one-core unit it also counts the time
 * in which the drawing thread or one of Audi's programs had the processor; own_ms does not. The kernel counts thread time in
 * clock ticks, so only the sum over many pictures means something. */
#ifdef __QNXNTO__
#include <pthread.h>
#include <sys/neutrino.h>
static unsigned long long dec_own(void){
 static int id=-1,tid;uint64_t v=0;int me=(int)pthread_self();
 if(id==-1||tid!=me){tid=me;id=ClockId(0,me);}
 return id==-1||ClockTime(id,NULL,&v)==-1?0:(unsigned long long)v;
}
#else
static unsigned long long dec_own(void){
#ifdef CLOCK_THREAD_CPUTIME_ID
 struct timespec t;if(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t))return (unsigned long long)t.tv_sec*1000000000ull+(unsigned long long)t.tv_nsec;
#endif
 return 0;
}
#endif
static unsigned long long dec_ns,dec_first,dec_own_ns;static unsigned dec_n,dec_max,dec_bytes;
static void timed(unsigned long long a,unsigned long long b,size_t n,unsigned long long own){
 unsigned ms=(unsigned)((b-a)/1000000ull);if(!dec_first)dec_first=a;dec_ns+=b-a;dec_own_ns+=own;dec_n++;dec_bytes+=(unsigned)n;if(ms>dec_max)dec_max=ms;
 if(dec_n%30==0){fprintf(stderr,"decode_frames=%u elapsed_ms=%u decode_ms=%u max_ms=%u bytes=%u own_ms=%u\n",dec_n,(unsigned)((b-dec_first)/1000000ull),(unsigned)(dec_ns/1000000ull),dec_max,dec_bytes,(unsigned)(dec_own_ns/1000000ull));dec_max=0;}
}
/* What memory costs cannot be seen at the desk, only on the unit: two ways of sparing it, neither of which changes a pixel.
 * 1 = reference pictures are fetched one block early, 2 = four rows of blocks are read and drawn at a time instead of the whole picture.
 * MMI_DECMEM: 0 to 3 = the sum of the ones wanted; "test" = all four in turn, a picture each, and the log says what each of them took. */
static int mem_way=-1,mem_test;
static struct {unsigned n,bytes;unsigned long long own,wall;} mem_sum[4];
static int mem_next(H264 *h){
 static unsigned n;int w;
 if(mem_way<0){const char *e=getenv("MMI_DECMEM");mem_test=e&&!strcmp(e,"test");mem_way=e&&*e>='0'&&*e<='3'?*e-'0':0;fprintf(stderr,"decoder_memory=%s\n",mem_test?"test":mem_way==0?"0":mem_way==1?"1":mem_way==2?"2":"3");}
 w=mem_test?(int)((n+n/4)&3):mem_way;n++; /* the order moves on, so that no way always gets the same kind of picture */
 h264_ahead(h,w&1);h264_batch(h,w&2?4:0);return w;
}
static void mem_note(int w,unsigned long long own,unsigned long long wall,size_t bytes){
 static unsigned n;int i;
 if(!mem_test)return;
 mem_sum[w].n++;mem_sum[w].own+=own;mem_sum[w].wall+=wall;mem_sum[w].bytes+=(unsigned)bytes;
 if(++n%300==0)for(i=0;i<4;i++)fprintf(stderr,"decoder_memory=%d pictures=%u own_ms=%u decode_ms=%u bytes=%u\n",i,mem_sum[i].n,(unsigned)(mem_sum[i].own/1000000ull),(unsigned)(mem_sum[i].wall/1000000ull),mem_sum[i].bytes);
}
static int ff_start(struct cp_h264 *d,const unsigned char *s,size_t n){
 const AVCodec *k=avcodec_find_decoder(AV_CODEC_ID_H264);
 end(d);
 if(!k)return -1;
 if(!(d->c=avcodec_alloc_context3(k)))return -1;
 if(!(d->c->extradata=av_mallocz(n+AV_INPUT_BUFFER_PADDING_SIZE)))return -1;
 memcpy(d->c->extradata,s,n);d->c->extradata_size=(int)n;
 d->c->thread_count=1;d->c->flags|=AV_CODEC_FLAG_LOW_DELAY;d->c->err_recognition=AV_EF_EXPLODE;
 d->c->opaque=d;d->c->get_buffer2=picture_memory;
 if(avcodec_open2(d->c,k,NULL)<0){fprintf(stderr,"decoder_create_error\n");return -1;}
 fprintf(stderr,"video_backend=ffmpeg\n");return 0;
}
int cp_h264_feed(struct cp_h264 *d,const unsigned char *s,size_t n){
 struct cp_h264_picture pic;unsigned long long a,b,oa,ob;int rc;
 if(!d||!d->configured||d->failed||!s||!n||n>MOST){fprintf(stderr,"decoder_input_rejected bytes=%u\n",(unsigned)n);return -1;}
 keep(s,n,!(d->frames%30));
 if(d->sw){
  const H264Pic *q;AVBufferRef *lent=NULL;int way=mem_next(d->sw);
  a=dec_now();oa=dec_own();memcpy(d->in,s,n);memset(d->in+n,0,64);rc=sw_units(d,d->in,n);ob=dec_own();b=dec_now();q=rc==1?h264_pic(d->sw):NULL;
  if(q&&size_ok(q->w,q->h)){
   timed(a,b,n,ob-oa);mem_note(way,ob-oa,b-a,n);
   memset(&pic,0,sizeof pic);d->width=(unsigned)q->w;d->height=(unsigned)q->h;
   pic.phone=1;pic.i420=q->y;pic.u=q->u;pic.v=q->v;pic.stride=(unsigned)q->stride;pic.cstride=(unsigned)q->cstride;
   pic.ids=h264_ids(d->sw);pic.serial=d->serial;pic.full_range=h264_full_range(d->sw);pic.buffer=lent=lend(d,(H264Pic*)q);
   pic.width=pic.visible_width=d->width;pic.height=pic.visible_height=d->height;
   if(!d->frames)fprintf(stderr,"decoder_first_picture=1 bytes=%u width=%u height=%u full_range=%d\n",(unsigned)n,d->width,d->height,pic.full_range);
   rc=d->out(d->ctx,&pic);av_buffer_unref(&lent);
   if(rc)return -1;
   d->frames++;d->sw_frames++;return 0;
  }
  sw_refused=1;fprintf(stderr,"fast_decoder=gave_up rc=%d bytes=%u n=%u\n",rc,(unsigned)n,d->sw_frames);
  /* a first picture stands alone, so FFmpeg can take over at once; later the next connection uses it */
  if(d->sw_frames||ff_start(d,d->head,d->head_size)){d->failed=1;return -1;}
 }
 if(av_new_packet(d->p,(int)n))return -1;
 memcpy(d->p->data,s,n);
 a=dec_now();oa=dec_own();rc=avcodec_send_packet(d->c,d->p);if(!rc)rc=avcodec_receive_frame(d->c,d->f);ob=dec_own();b=dec_now();
 av_packet_unref(d->p);
 timed(a,b,n,ob-oa);
 if(rc||!size_ok(d->f->width,d->f->height)||d->f->linesize[0]!=d->f->width||d->f->data[1]!=d->f->data[0]+d->f->width*d->f->height){
  fprintf(stderr,"decode_fail rc=%d size=%dx%d bytes=%u n=%u\n",rc,d->f->width,d->f->height,(unsigned)n,d->frames);
  av_frame_unref(d->f);d->failed=1;return -1;}
 memset(&pic,0,sizeof pic);d->width=(unsigned)d->f->width;d->height=(unsigned)d->f->height;
 pic.phone=1;pic.i420=d->f->data[0];pic.full_range=d->f->color_range==AVCOL_RANGE_JPEG||d->f->format==AV_PIX_FMT_YUVJ420P;
 if(d->f->buf[0]&&pic.i420==d->f->buf[0]->data&&
    d->f->buf[0]->size>=(size_t)d->width*d->height*3/2)
  pic.buffer=d->f->buf[0];
 pic.width=pic.visible_width=d->width;pic.height=pic.visible_height=d->height;
 if(!d->frames)fprintf(stderr,"decoder_first_picture=1 bytes=%u width=%u height=%u\n",(unsigned)n,d->width,d->height);
 rc=d->out(d->ctx,&pic);av_frame_unref(d->f);
 if(rc)return -1;
 d->frames++;return 0;
}
static int config(void *v,const mmi_avc_config *c,const unsigned char *s,size_t n){
 struct cp_h264 *d=v;
 end(d);d->configured=0;
 if(!s||n<8||s[5]!=c->profile||s[7]!=c->level||c->sps_count!=1||c->pps_count!=1||(c->profile!=100&&c->profile!=66)||(c->level!=30&&c->level!=31)||n>2048||d->failed)return -1;
 av_log_set_level(AV_LOG_ERROR);keep(s,n,1);
 memcpy(d->head,s,n);d->head_size=n;
 if(!sw_start(d,s,n))fprintf(stderr,"video_backend=fast profile=%u level=%u\n",c->profile,c->level);
 else if(ff_start(d,s,n))return -1;
 d->configured=1;return 0;
}
/* the same start for a phone whose profile and level are its own choice (Android): the decoders say themselves what they cannot read */
int cp_h264_begin(struct cp_h264 *d,const unsigned char *s,size_t n){
 if(!d||!s||n<8||n>2048||d->failed)return -1;
 end(d);d->configured=0;av_log_set_level(AV_LOG_ERROR);keep(s,n,1);memcpy(d->head,s,n);d->head_size=n;
 fprintf(stderr,"android_video_profile=%u level=%u\n",s[5],s[7]);
 if(!sw_start(d,s,n))fprintf(stderr,"video_backend=fast\n");else if(ff_start(d,s,n))return -1;
 d->configured=1;return 0;
}
/* the phone stamps each picture (nanoseconds). The clocks differ, so compare with the quickest one seen. */
static long long lag_best;static unsigned lag_max;static int lag_known;
unsigned cp_h264_lag_ms(void){unsigned x=lag_max;lag_max=0;return x;}
static int frame(void *v,const unsigned char *s,size_t n,uint64_t t){
 if(t){
  long long sent=(long long)(t/1000000ull),late=(long long)(dec_now()/1000000ull)-sent;
  if(!lag_known||late<lag_best){lag_best=late;lag_known=1;}
  if(late-lag_best<100000&&(unsigned)(late-lag_best)>lag_max)lag_max=(unsigned)(late-lag_best);
 }
 return cp_h264_feed(v,s,n);
}
int cp_h264_flush(struct cp_h264 *d){return !d||d->failed?-1:0;}
int cp_h264_screen_decoder(struct cp_h264 *d,struct cp_screen_decoder *o){
 if(!d||!o)return -1;
 o->context=d;o->configure=config;o->frame=frame;return 0;
}

#include "fixture.h"
static int verify_picture(void *v,const struct cp_h264_picture *p){
 unsigned *count=v,i,val=2166136261u;static unsigned char *flat;const unsigned char *px=p->i420;
 if(*count>=2||p->width!=800||p->height!=480)return -1;
 if(p->stride){if(!flat&&!(flat=malloc(576000)))return -1;cp_h264_flatten(p,flat);px=flat;}
 for(i=0;i<576000;i++)val=(val^px[i])*16777619u;
 if(val!=check[*count])return -1;
 ++*count;return 0;
}
int rx15_decode_check(void){
 unsigned count=0;
 mmi_avc_config meta={100,0,31,4,1,1,0};
 struct cp_h264 *d=cp_h264_create(verify_picture,&count);
 int ok=d&&!config(d,&meta,cfg,sizeof cfg)&&!cp_h264_feed(d,idr,sizeof idr)&&!cp_h264_feed(d,pred,sizeof pred)&&count==2;
 cp_h264_destroy(d);
 printf("rx15_decoder_check=%s pictures=%u\n",ok?"pass":"fail",count);
 return ok?0:-1;
}
