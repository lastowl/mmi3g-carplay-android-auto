/* SPDX-License-Identifier: GPL-3.0-only
 * Wireless CarPlay in the car: --wireless MANAGER IDENTITY_DIR CRYPTO SETTINGS DEVICE. DEVICE is the Bluetooth channel Audi's
 * phone program opened for us (/dev/spp1). Wi-Fi: whole frames on MMI_AIR_IF (uap0). The session itself is air_live.c. */
#include "air_live.h"
#include "status_page.h"
#include "gf_stream.h"
#include "video_session.h"
#include "air.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
extern volatile int mmi_live_stop;
static int out_frame(void *v,const unsigned char *f,size_t n){return mmi_air_send(v,f,n);}
static int in_frames(void *v,void (*to)(void *,const unsigned char *,size_t),void *x){return mmi_air_read(v,to,x);}
static int tick(void *v,uint64_t now,int stage,unsigned long frames){
 static const char *const name[]={"air_bluetooth","air_wifi","air_called","air_called"};static uint64_t beat;static int seen;(void)v;(void)frames;
 if(!beat||now-beat>=5000){beat=now;alarm(30);}
 if(!seen&&(mmi_gf_stream_phone_shown()||mmi_gf_vcap_active())){seen=1;puts("receiver_first_frame=1");}
 if(!seen)mmi_status_stage(name[stage&3]);
 return mmi_gf_stream_expired();
}
int mmi_air_car(struct mmi_video_output *out,const char *identity,const char *crypto,const char *settings,const char *device){
 struct mmi_air_live L;const char *ended="wifi_open",*why="",*name=getenv("MMI_AIR_IF"),*g=getenv("MMI_GPS"),*q=getenv("MMI_AIR_SILENT_MS");struct mmi_air *air=NULL;int rc,fd=-1;struct termios t;
 memset(&L,0,sizeof L);signal(SIGPIPE,SIG_IGN);if(!name||!*name)name="uap0";
 mmi_status_wireless();mmi_status_attach(out);mmi_status_stage("air_bluetooth");alarm(30);
 if(!(air=mmi_air_open(name,L.mac,&why))){printf("air_open=%s errno=%d\n",why,errno);rc=32;goto done;}
 printf("air_open=1 filter=%s\n",mmi_air_filter(air));
 /* "fd:3": a channel the starting program holds open already */
 fd=!strncmp(device,"fd:",3)?atoi(device+3):open(device,O_RDWR|O_NONBLOCK|O_NOCTTY);
 if(fd<0){printf("bluetooth_open errno=%d\n",errno);ended="bluetooth_open";rc=66;goto done;}
 if(isatty(fd)&&!tcgetattr(fd,&t)){t.c_iflag=0;t.c_oflag=0;t.c_lflag=0;t.c_cflag=(t.c_cflag&~(CSIZE|PARENB))|CS8|CREAD|CLOCAL;t.c_cc[VMIN]=1;t.c_cc[VTIME]=0;tcsetattr(fd,TCSANOW,&t);}
 L.identity_dir=identity;L.crypto=crypto;L.settings=settings;L.bt_in=L.bt_out=fd;L.link=air;L.send=out_frame;L.poll=in_frames;L.video=out;L.tick=tick;
 L.silent_ms=q?(unsigned)atoi(q):12000;L.no_call_ms=60000;
 if(g&&*g=='1'&&(L.gps=gps_open(getenv("MMI_GPS_FILE")))){enum gps_state s=gps_latest(L.gps,NULL,NULL);if(s==GPS_OK||s==GPS_STALE||s==GPS_NO_FIX)L.position=1;}
 {extern int navfile_on(void);if(navfile_on())L.position|=2;}
 rc=mmi_air_live(&L,&ended);
done:
 alarm(20);printf("session_end=%s rc=%d\n",ended,rc);
 if(air){const struct mmi_air_counts *c=mmi_air_counts(air);printf("air in=%lu out=%lu cut=%lu damaged=%lu full=%lu\n",c->in,c->out,c->cut,c->damaged,c->full);}
 gps_close(L.gps);mmi_status_finish(rc,ended,mmi_live_stop);
 if(fd>=0)close(fd);
 mmi_air_close(air);return rc;
}
