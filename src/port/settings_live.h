/* SPDX-License-Identifier: GPL-3.0-only. The settings page on the real screen, with the knob from panel.c. */
#ifndef MMI_SETTINGS_LIVE_H
#define MMI_SETTINGS_LIVE_H
#include "panel.h"
#include "settings_page.h"
#include "status_page.h"
int settings_live_can(void);                 /* the start script gave a file to keep the choices in */
int settings_live_open(struct panel *,int phone,unsigned pictures_a_second);
int settings_live_up(void);
/* Call after panel_step. Everything but the closing is done here; the caller acts on what comes back. */
enum settings_do settings_live_step(struct panel *,int *night);
void settings_live_close(struct panel *);
/* no phone: until a choice, a button, `end` appearing, or a minute without a touch */
int settings_live_alone(struct mmi_video_output *,const char *end);
#endif
