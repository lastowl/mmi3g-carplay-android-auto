/* SPDX-License-Identifier: GPL-3.0-only
 * Our own settings page. It needs no phone; with one connected it is drawn in place of the phone's picture and the phone stays connected.
 * Only the choices and the drawing are here: who owns the knob and the screen is the caller's business. */
#ifndef MMI_SETTINGS_PAGE_H
#define MMI_SETTINGS_PAGE_H
enum settings_do {SETTINGS_NOTHING,SETTINGS_REDRAW,SETTINGS_BACK,SETTINGS_TO_MMI,SETTINGS_NIGHT,SETTINGS_RECONNECT,SETTINGS_UPDATE};
struct settings_choice {int night,picture,android,automatic,gps,nav,net,android_net,air,maps,online;}; /* net: from the iPhone; android_net: over USB debugging; maps: Audi's Google Earth map asks us (after the next start of the MMI). night: 0 automatic 1 day 2 night; picture (CarPlay): 0 smoother 1 balanced 2 sharper; android: 0 smoother 1 sharper */
struct settings_page {
 struct settings_choice now,in_use;   /* in_use: what this connection was made with */
 int row,editing,extra,before;              /* a press on a choice: the knob changes it, the next press keeps it, back gives the old one */
 int phone;                           /* 0 none, 1 CarPlay, 2 Android Auto */
 int update;                          /* 0 not offered, 1 may look on an SD card, 2 found one that is newer */
 char update_to[24],update_note[2][80]; /* its version; what the last look said */
 char status[4][64];                  /* plain lines from the caller */
};
void settings_load(struct settings_page *,const char *file);
int settings_save(const struct settings_page *,const char *file);
void settings_open(struct settings_page *,int phone);
void settings_at_update(struct settings_page *);   /* open at the update row: after a look */
enum settings_do settings_turn(struct settings_page *,int clicks);
enum settings_do settings_press(struct settings_page *);
enum settings_do settings_back(struct settings_page *);
void settings_render(const struct settings_page *,unsigned char *i420);  /* 800x480 */
#endif
