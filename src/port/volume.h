/* The volume that Audi's menus know, read from the memory of MMI3GApplication (K0942_4). Reading only. */
/* starts looking for it on its own thread; harmless to repeat */
void mmi_volume_begin(void);
/* 0..255, or -1: not known (not found yet, other firmware, no answer) */
int mmi_volume_level(void);
/* desk: finds it and prints every change for that many seconds */
int mmi_volume_watch(int seconds);
