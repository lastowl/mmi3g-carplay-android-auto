#ifndef MMI_PANEL_H
#define MMI_PANEL_H
#include "cp_plist.h"
#include "cp_io.h"
#define KNOB_UID "4d4d4901"
#define MEDIA_UID "4d4d4902"
#define SCREEN_UID "b7e6c5a0-1111-4000-8000-000000000001"
struct panel {
 /* our own settings page is up: the knob is for it, and the phone only hears that the last press ended */
 int page,page_turns,page_presses,page_backs;unsigned page_was;
 /* Android: page stays 1 and everything is collected here instead of being sent; wheel counts as for the phone */
 int native,page_wheel,page_voice;unsigned page_media;
 struct cp_knob knob;
 int fd,disabled,layout,exit_requested,remote_off;unsigned reopened;
 /* Switching between CarPlay and the MMI's own screens with the car's buttons
    (A6 C7 panel): hidden = the MMI is on screen and CarPlay stays connected;
    leave / enter = what the session has to do next. */
 int hidden,leave,enter,lost,owner_was;unsigned left_by;int paused;uint64_t play_up;uint64_t owner_at,asked_at;char ask;int ask_n,quiet,quiet_stuck;unsigned quiet_fails,requests;uint64_t asked_row,let_go;uint64_t quiet_at;unsigned key0,key3,was0,was3,leaves,enters;uint64_t menu_at,looked;
 int shown;unsigned siri;uint64_t asked_siri;uint64_t front_at,asked_other; /* CarPlay came to the front; last look for another source chosen */
 unsigned clicks,steps,homes,backs,media,media_sent,tracks,volume;uint64_t volume_until,volume_at;
 unsigned soft,short_reads,unknown,duplicates,txfail,last_ack;unsigned seq,acks,other,accepted,rejected,ignored;
 uint64_t due,held,release_at;
};
typedef int (*panel_tx)(void *,const unsigned char *,size_t);
int panel_info(struct cp_plist *);
int panel_keyframe(struct panel *,panel_tx,void *);
int panel_night(struct panel *,int night,panel_tx,void *);
/* Play/pause key: down, and up again by itself a moment later (panel_step). */
int panel_play(struct panel *,uint64_t now,panel_tx,void *);
/* The voice button: down (1) then up (0). */
int panel_siri(struct panel *,int,panel_tx,void *);
void panel_close(struct panel *);
/* CarPlay is in front now: tell the entry in Audi's menus, which stops Audi's own source. */
void panel_front(struct panel *,uint64_t now);
/* The session is over: the speech button is Audi's again. */
void panel_gone(void);
/* A source button left CarPlay: what starts now in the menus is a person's choice. */
void panel_chosen(void);
void panel_step(struct panel *,uint64_t,int (*)(void),panel_tx,void *);
/* Runs until stopped: makes the file whenever MENU is pressed twice within 0.7 s. */
int mmi_panel_watch(const char *file);
#endif
