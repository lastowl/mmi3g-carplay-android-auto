/* SPDX-License-Identifier: GPL-3.0-only */
#include "sound_codec.h"
#include <stdlib.h>
#include <string.h>
#include "libavcodec/avcodec.h"
#include "opus.h"
/* USAC is another format; FFmpeg names this helper of it even when it is left out */
int ff_aac_usac_reset_state(void *a,void *b){(void)a;(void)b;return -1;}
struct mmi_snd{int kind;AVCodecContext *x;AVPacket *p;AVFrame *f;OpusDecoder *o;};
struct mmi_voice{OpusEncoder *e;};
struct mmi_snd *mmi_snd_open(int kind,unsigned rate){
 struct mmi_snd *s=calloc(1,sizeof *s);const AVCodec *c;int rc;if(!s)return NULL;s->kind=kind;
 if(kind==MMI_SND_OPUS){s->o=opus_decoder_create(48000,1,&rc);if(!s->o)goto bad;return s;}
 if(kind!=MMI_SND_AAC||(rate!=44100&&rate!=48000)||!(c=avcodec_find_decoder_by_name("aac_fixed"))||!(s->x=avcodec_alloc_context3(c)))goto bad;
 /* what would stand in a file's heading: AAC-LC, the rate, two channels */
 if(!(s->x->extradata=av_mallocz(2+AV_INPUT_BUFFER_PADDING_SIZE)))goto bad;
 s->x->extradata[0]=rate==44100?0x12:0x11;s->x->extradata[1]=rate==44100?0x10:0x90;s->x->extradata_size=2;
 if(avcodec_open2(s->x,c,NULL)<0||!(s->p=av_packet_alloc())||!(s->f=av_frame_alloc()))goto bad;
 return s;
bad:mmi_snd_close(s);return NULL;}
int mmi_snd_decode(struct mmi_snd *s,const unsigned char *b,size_t n,short *out){
 int i,k,made=0;if(!s||!b||!n||n>8192)return -1;
 if(s->o){made=opus_decode(s->o,b,(opus_int32)n,out,MMI_SND_FRAMES,0);if(made<0)return -1;
  for(i=made-1;i>=0;i--)out[2*i]=out[2*i+1]=out[i];return made;}
 if(av_new_packet(s->p,(int)n)<0)return -1;
 memcpy(s->p->data,b,n);k=avcodec_send_packet(s->x,s->p);av_packet_unref(s->p);if(k<0)return -1;
 while(avcodec_receive_frame(s->x,s->f)>=0){const int *l,*r;
  if(s->f->format!=AV_SAMPLE_FMT_S32P||s->f->nb_samples<1||made+s->f->nb_samples>MMI_SND_FRAMES)return -1;
  l=(const int *)s->f->extended_data[0];r=s->f->ch_layout.nb_channels>1?(const int *)s->f->extended_data[1]:l;
  for(i=0;i<s->f->nb_samples;i++){out[2*(made+i)]=(short)(l[i]>>16);out[2*(made+i)+1]=(short)(r[i]>>16);}
  made+=s->f->nb_samples;}
 return made;}
void mmi_snd_close(struct mmi_snd *s){if(!s)return;if(s->o)opus_decoder_destroy(s->o);if(s->f)av_frame_free(&s->f);if(s->p)av_packet_free(&s->p);if(s->x)avcodec_free_context(&s->x);free(s);}
struct mmi_voice *mmi_voice_open(void){struct mmi_voice *v=calloc(1,sizeof *v);int rc;const char *c=getenv("MMI_VOICE_EFFORT");
 if(!v)return NULL;v->e=opus_encoder_create(MMI_VOICE_RATE,1,OPUS_APPLICATION_VOIP,&rc);if(!v->e){free(v);return NULL;}
 opus_encoder_ctl(v->e,OPUS_SET_BITRATE(32000));opus_encoder_ctl(v->e,OPUS_SET_COMPLEXITY(c?atoi(c):1));
 opus_encoder_ctl(v->e,OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));opus_encoder_ctl(v->e,OPUS_SET_LSB_DEPTH(16));return v;}
int mmi_voice_pack(struct mmi_voice *v,const short *in,unsigned char *out,int room){int n=v?opus_encode(v->e,in,MMI_VOICE_IN,out,room):-1;return n<1?-1:n;}
void mmi_voice_close(struct mmi_voice *v){if(v){opus_encoder_destroy(v->e);free(v);}}
