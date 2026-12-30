/* While CarPlay is in front, Audi's menus must not react to the main knob, its press
 * and BACK: they get every one of those messages too. Everything else (volume, MENU,
 * the source buttons, the steering wheel) stays theirs. */
/* 1: quiet, 0: normal again. Harmless to repeat.
 * 0: it is so, checked by reading it back. -1: not done; after a 1 the menus are as they
 * were. -2: a 1 failed and so did putting it back: ask for 0 again until it works. */
int mmi_menus_quiet(int on);
/* the main loop is alive at this time; and, from another thread: give the knob back when
 * it has not been for 2 s (then no more silencing in this program) */
void mmi_menus_beat(unsigned ms);
void mmi_menus_check(unsigned ms);
/* for the test: the same with another folder in place of /proc */
int mmi_menus_quiet_at(const char *proc,int on);
void mmi_menus_check_at(const char *proc,unsigned ms);
/* the process number of Audi's menus, 0: not found or another firmware */
int mmi_menus_pid(void);
