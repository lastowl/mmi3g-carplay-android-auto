/* SPDX-License-Identifier: GPL-3.0-only
 * usbd_disconnect() cancels the library's event thread and joins it with no time limit
 * (libusbdi.so.2 of K0942_4: pthread_cancel 0x8498, pthread_join 0x84a2). If that thread
 * does not end, everything after it in our cleanup would never run. So it runs in a
 * thread of its own and is given 2 s; after one that hung, 0.3 s for the others.
 * One that hangs keeps its memory; the process exit closes the connection.
 * returns the library's answer, or -2 when it did not come back. */
#ifndef USB_BOUND_H
#define USB_BOUND_H
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
struct usbd_connection;
int usb_disconnect_bounded(int (*fn)(struct usbd_connection *),struct usbd_connection *c,const char *name);
/* 1 once any disconnect has hung: the library must stay loaded then */
int usb_disconnect_hung(void);
#endif
