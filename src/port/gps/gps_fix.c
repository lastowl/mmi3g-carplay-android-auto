/* SPDX-License-Identifier: GPL-3.0-or-later. See car_gps.h. Layout and units: NOTES.md.
 * Whole numbers only, so nothing is lost in floating point. */
#include "car_gps.h"
#include <stdio.h>
#include <string.h>
#define MOVING 100 /* 1 km/h: below it the service's heading means nothing */
static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t u32(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static unsigned days_in(unsigned y,unsigned m){static const uint8_t d[12]={31,28,31,30,31,30,31,31,30,31,30,31};return m==2&&!(y%4)&&(y%100||!(y%400))?29:d[m-1];}
int gps_parse(const uint8_t *b,size_t n,struct gps_fix *f){
 if(!b||!f||n!=GPS_RECORD)return -1;
 memset(f,0,sizeof *f);
 f->stamp=u32(b);f->lat_e6=(int32_t)u32(b+8);f->lon_e6=(int32_t)u32(b+12);f->height_dm=(int32_t)u32(b+16);f->speed_ckmh=(int32_t)u32(b+20);
 f->heading_d10=u16(b+24);f->year=u16(b+26);f->month=b[28];f->day=b[29];f->hour=b[30];f->minute=b[31];f->second=b[32];
 f->dimension=b[33];f->hdop_d10=u16(b+34);f->satellites=(int)u16(b+40);
 f->good=!u16(b+4)&&(f->dimension==2||f->dimension==3)&&f->lat_e6>=-90000000&&f->lat_e6<=90000000&&f->lon_e6>=-180000000&&f->lon_e6<=180000000&&(f->lat_e6||f->lon_e6)
  &&f->speed_ckmh>=0&&f->speed_ckmh<=50000&&f->heading_d10<=3600&&f->height_dm>-10000&&f->height_dm<100000;
 f->time_good=f->good&&f->year>=2024&&f->year<2100&&f->month>=1&&f->month<=12&&f->day>=1&&f->day<=days_in(f->year,f->month)&&f->hour<24&&f->minute<60&&f->second<60;
 return 0;
}
/* ---- Android Auto ---- */
struct out {uint8_t b[64];size_t n;};
static void num(struct out *o,uint64_t v){while(v>127){o->b[o->n++]=(uint8_t)(v|128);v>>=7;}o->b[o->n++]=(uint8_t)v;}
/* negative int32 values are ten bytes long, as protobuf wants; six fields of at most 11 bytes: see the size test */
static void field(struct out *o,int f,int32_t v){num(o,(uint64_t)f<<3);num(o,(uint64_t)(int64_t)v);}
size_t gps_android(const struct gps_fix *f,uint8_t *b,size_t room){
 struct out o={{0},0};unsigned dop;
 if(!f||!b||!f->good)return 0;
 dop=f->hdop_d10<10?10:f->hdop_d10>999?999:f->hdop_d10;
 field(&o,2,f->lat_e6*10);field(&o,3,f->lon_e6*10);
 field(&o,4,(int32_t)dop*500);              /* mm: 5 m for each unit of HDOP, an estimate */
 if(f->dimension==3)field(&o,5,f->height_dm*10); /* cm */
 field(&o,6,(f->speed_ckmh*25+4)/9);        /* mm a second */
 if(f->speed_ckmh>=MOVING)field(&o,7,(int32_t)(f->heading_d10%3600)*100000);
 if(o.n>127||o.n+2>room)return 0;
 b[0]=1<<3|2;b[1]=(uint8_t)o.n;memcpy(b+2,o.b,o.n);return o.n+2;
}
/* ---- NMEA 0183 ---- */
static size_t finish(char *t,size_t room,int n){
 unsigned sum=0;int i;
 if(n<0||(size_t)n+4>room)return 0;
 for(i=1;i<n;i++)sum^=(uint8_t)t[i];
 return (size_t)n+(size_t)snprintf(t+n,room-(size_t)n,"*%02X",sum);
}
static void place(char *t,size_t room,int32_t v,int wide,char plus,char minus){
 uint32_t a=v<0?(uint32_t)-v:(uint32_t)v,m=(a%1000000u*3u+2u)/5u; /* ten-thousandths of a minute, at most 599999 */
 snprintf(t,room,"%0*u%02u.%04u,%c",wide,(unsigned)(a/1000000u),(unsigned)(m/10000u),(unsigned)(m%10000u),v<0?minus:plus);
}
size_t gps_gga(const struct gps_fix *f,char *t,size_t room){
 char lat[20],lon[20],high[20]="";unsigned dop,h;
 if(!f||!t||!f->good||!f->time_good)return 0;
 place(lat,sizeof lat,f->lat_e6,2,'N','S');place(lon,sizeof lon,f->lon_e6,3,'E','W');
 dop=f->hdop_d10<1?1:f->hdop_d10>999?999:f->hdop_d10;h=(unsigned)(f->height_dm<0?-f->height_dm:f->height_dm);
 if(f->dimension==3)snprintf(high,sizeof high,"%s%u.%u",f->height_dm<0?"-":"",h/10,h%10);
 return finish(t,room,snprintf(t,room,"$GPGGA,%02u%02u%02u.00,%s,%s,1,%02u,%u.%u,%s,M,0.0,M,,",f->hour,f->minute,f->second,lat,lon,
  f->satellites>99?99u:(unsigned)f->satellites,dop/10,dop%10,high));
}
size_t gps_rmc(const struct gps_fix *f,char *t,size_t room){
 char lat[20],lon[20],course[12]="";unsigned knots;
 if(!f||!t||!f->good||!f->time_good)return 0;
 place(lat,sizeof lat,f->lat_e6,2,'N','S');place(lon,sizeof lon,f->lon_e6,3,'E','W');
 knots=((unsigned)f->speed_ckmh*250u+231u)/463u; /* hundredths: 1 knot is 1.852 km/h */
 if(f->speed_ckmh>=MOVING)snprintf(course,sizeof course,"%u.%u",f->heading_d10%3600/10,f->heading_d10%10);
 return finish(t,room,snprintf(t,room,"$GPRMC,%02u%02u%02u.00,A,%s,%s,%u.%02u,%s,%02u%02u%02u,,,A",f->hour,f->minute,f->second,lat,lon,
  knots/100,knots%100,course,f->day,f->month,f->year%100));
}
