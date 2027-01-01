/* SPDX-License-Identifier: GPL-3.0-or-later
 * The car's own position for a connected phone. Not used by any release yet: see NOTES.md.
 * Source: the read-only file AllGps of Audi's position service (ndr). Never /dev/flexgps: one program at a time, the navigation needs it.
 * Nothing in here prints or stores a position. */
#ifndef MMI_CAR_GPS_H
#define MMI_CAR_GPS_H
#include <stddef.h>
#include <stdint.h>
#define GPS_NODE "/dev/ndr/name/sensor/GPS/AllGps"
#define GPS_RECORD 56
struct gps_fix {
 uint32_t stamp;                  /* the service's own clock, ms; new in every record */
 int good;                        /* 1: status 0, 2D or 3D, a place on earth that is not exactly 0/0 */
 int dimension,satellites;        /* 3 = 3D */
 int32_t lat_e6,lon_e6;           /* millionths of a degree */
 int32_t height_dm;               /* above sea level */
 int32_t speed_ckmh;              /* hundredths of a km/h */
 unsigned heading_d10,hdop_d10;   /* tenths of a degree from north (0 when parked); tenths */
 int time_good;                   /* the satellites' time below is usable, UTC */
 unsigned year,month,day,hour,minute,second;
};
/* ---- pure functions ---- */
/* 0: a whole record was read (it may still be not good), -1: not a record */
int gps_parse(const uint8_t *,size_t,struct gps_fix *);
/* bytes written, 0 when there is nothing worth sending or no room */
size_t gps_android(const struct gps_fix *,uint8_t *,size_t);  /* Android Auto SensorBatch, sent as message 0x8003 on the sensor channel */
size_t gps_gga(const struct gps_fix *,char *,size_t);         /* one sentence, no line end */
size_t gps_rmc(const struct gps_fix *,char *,size_t);
/* ---- reader: one thread; the calls below never wait for the file ---- */
enum gps_state {GPS_NO_FILE,GPS_WAITING,GPS_NO_FIX,GPS_STALE,GPS_OK};
struct gps_reader;
struct gps_reader *gps_open(const char *node);                /* NULL: GPS_NODE */
/* GPS_OK: *fix is good and at most a few seconds old; *number changes with every new record. Otherwise neither is touched */
enum gps_state gps_latest(struct gps_reader *,struct gps_fix *fix,unsigned *number);
const char *gps_state_name(enum gps_state);                   /* safe for the log */
void gps_close(struct gps_reader *);                          /* at most about half a second */
/* ---- wired CarPlay (iAP2 control messages) ---- */
struct gps_carplay {int gga,rmc;uint32_t gga_every,rmc_every;uint64_t gga_at,rmc_at;unsigned number;int gga_due,rmc_due,sending;struct gps_fix fix;};
/* the value of identification parameter 22 */
size_t gps_carplay_offer(uint8_t *,size_t);
/* 1: the message was about the position and is dealt with, 0: not ours. Damaged requests turn sending off */
int gps_carplay_message(struct gps_carplay *,uint16_t id,const uint8_t *,size_t);
void gps_carplay_fix(struct gps_carplay *,const struct gps_fix *,unsigned number,uint64_t now_ms);
/* the next whole frame for the link, 0: none. The same one again until gps_carplay_sent */
size_t gps_carplay_next(struct gps_carplay *,uint8_t *,size_t);
void gps_carplay_sent(struct gps_carplay *);
#endif
