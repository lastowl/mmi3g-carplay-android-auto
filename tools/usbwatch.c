/* usbwatch: list USB devices as they come and go, with their descriptors.
 * Read only: opens no pipe, sends no request, selects no configuration, reads
 * no strings (so no names or serial numbers).
 * usage: usbwatch <max_wait_s> <s_after_apple_device>
 * exit 0: an Apple device was seen; 1: none; 2: USB service not usable */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <dlfcn.h>
#include <pthread.h>
#include "usbdi.h"
#define APPLE 0x05ac
static int android; /* the last device looked at is an Android phone; the car's own modem (1bc7) is not */
static int maker(unsigned v)
{
	static const unsigned short m[] = { 0x18d1,0x2717,0x04e8,0x22b8,0x2a70,0x22d9,0x12d1,0x0fce,0x1004,0x0bb4,0x2d95,0x19d2,0x2ae5,0x0e8d,0x339b,0x0b05,0x17ef,0x1bbb,0x0421,0x2e04,0x05c6 };
	unsigned k;
	for (k = 0; k < sizeof m / sizeof *m; k++) if (m[k] == v) return 1;
	return 0;
}
#define NQ 256
static struct { int gone; unsigned ms; usbd_device_instance_t i; } q[NQ];
static unsigned qh, qt, lost;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static struct timespec t0;
static unsigned ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned)((t.tv_sec - t0.tv_sec) * 1000 + (t.tv_nsec - t0.tv_nsec) / 1000000);
}
static void put(usbd_device_instance_t *i, int gone)
{
	pthread_mutex_lock(&mu);
	if (qh - qt < NQ) { q[qh % NQ].gone = gone; q[qh % NQ].ms = ms(); q[qh % NQ].i = *i; qh++; } else lost++;
	pthread_mutex_unlock(&mu);
}
static void ins(struct usbd_connection *c, usbd_device_instance_t *i) { (void)c; put(i, 0); }
static void rem(struct usbd_connection *c, usbd_device_instance_t *i) { (void)c; put(i, 1); }
static void late(int s) { static const char m[] = "usbwatch=stuck\n"; (void)s; write(1, m, sizeof m - 1); _exit(3); }

static int (*p_connect)(usbd_connect_parm_t *, struct usbd_connection **);
static int (*p_disconnect)(struct usbd_connection *);
static int (*p_attach)(struct usbd_connection *, usbd_device_instance_t *, size_t, struct usbd_device **);
static int (*p_detach)(struct usbd_device *);
static usbd_device_descriptor_t *(*p_dev)(struct usbd_device *, struct usbd_desc_node **);
static usbd_descriptors_t *(*p_parse)(struct usbd_device *, struct usbd_desc_node *, uint8_t, int, struct usbd_desc_node **);

static const char *what(usbd_interface_descriptor_t *f)
{
	unsigned c = f->bInterfaceClass, s = f->bInterfaceSubClass, p = f->bInterfaceProtocol;
	if (c == 6) return "photos (PTP)";
	if (c == 1) return s == 1 ? "audio control" : "audio stream";
	if (c == 3) return "HID (iPod control)";
	if (c == 0xff && s == 0xfe && p == 2) return "usbmux";
	if (c == 0xff && s == 0xf0) return "iAP2 or Apple vendor";
	if (c == 0xff && s == 0xfd) return "Apple network (tether)";
	if (c == 2 && s == 13) return "NCM network control";
	if (c == 10) return "network data";
	if (c == 8) return "storage";
	if (c == 9) return "hub";
	return "";
}
static void dump(struct usbd_connection *c, usbd_device_instance_t *src)
{
	usbd_device_instance_t i;
	struct usbd_device *d = NULL;
	struct usbd_desc_node *root = NULL, *cn, *in;
	usbd_device_descriptor_t *dd;
	usbd_descriptors_t *x;
	int a, b, e, rc;
	android = 0;
	memset(&i, 0xff, sizeof i);
	i.path = src->path; i.devno = src->devno; i.generation = src->generation;
	if ((rc = p_attach(c, &i, 0, &d)) != 0 || !d) { printf("  attach rc=%d\n", rc); return; }
	dd = p_dev(d, &root);
	if (dd && root) {
		printf("  device usb=%x class=%u vid=%04x pid=%04x rel=%x configs=%u\n", dd->bcdUSB, dd->bDeviceClass,
		    dd->idVendor, dd->idProduct, dd->bcdDevice, dd->bNumConfigurations);
		for (a = 0; a < 8; a++) {
			cn = NULL;
			x = p_parse(d, root, USB_DESC_CONFIGURATION, a, &cn);
			if (!x || !cn) break;
			printf("  config %u interfaces=%u attr=%x max_ma=%u\n", x->configuration.bConfigurationValue,
			    x->configuration.bNumInterfaces, x->configuration.bmAttributes, x->configuration.MaxPower * 2u);
			for (b = 0; b < 32; b++) {
				in = NULL;
				x = p_parse(d, cn, USB_DESC_INTERFACE, b, &in);
				if (!x || !in) break;
				if (dd->idVendor != APPLE && dd->idVendor != 0x1bc7) {
					unsigned c = x->interface.bInterfaceClass, s = x->interface.bInterfaceSubClass, p = x->interface.bInterfaceProtocol;
					if ((c == 6 && s == 1) || (c == 0xff && s == 0x42 && p == 1) || (c == 0xff && s == 0xff && !p && maker(dd->idVendor))) android = 1;
				}
				printf("    if %u alt %u class %02x/%02x/%02x %s\n", x->interface.bInterfaceNumber,
				    x->interface.bAlternateSetting, x->interface.bInterfaceClass, x->interface.bInterfaceSubClass,
				    x->interface.bInterfaceProtocol, what(&x->interface));
				for (e = 0; e < 16; e++) {
					x = p_parse(d, in, USB_DESC_ENDPOINT, e, NULL);
					if (!x) break;
					printf("      ep %02x type %u max %u\n", x->endpoint.bEndpointAddress,
					    x->endpoint.bmAttributes & 3u, x->endpoint.wMaxPacketSize);
				}
			}
		}
	}
	rc = p_detach(d);
	if (rc) printf("  detach rc=%d\n", rc);
}
int main(int argc, char **argv)
{
	static const char *libs[] = { "libusbdi.so.2", "/lib/libusbdi.so.2", "/mnt/efs-system/lib/libusbdi.so.2" };
	void *h = NULL;
	usbd_connect_parm_t cp;
	usbd_device_ident_t id;
	usbd_funcs_t fn;
	struct usbd_connection *c = NULL;
	unsigned k, wait_s, after_s, apple = 0, apple_ms = 0, last = 0;
	int rc;
	if (argc != 3) { printf("usage: usbwatch <max_wait_s> <s_after_apple_device>\n"); return 2; }
	setvbuf(stdout, NULL, _IOLBF, 0);
	wait_s = (unsigned)atoi(argv[1]); after_s = (unsigned)atoi(argv[2]);
	clock_gettime(CLOCK_MONOTONIC, &t0);
	signal(SIGALRM, late);
	alarm(wait_s + after_s + 30);
	for (k = 0; k < 3 && !h; k++) h = dlopen(libs[k], RTLD_NOW);
	if (!h) { printf("no libusbdi: %s\n", dlerror()); return 2; }
#define L(v, n) if (!(*(void **)&v = dlsym(h, n))) { printf("missing %s\n", n); return 2; }
	L(p_connect, "usbd_connect") L(p_disconnect, "usbd_disconnect") L(p_attach, "usbd_attach")
	L(p_detach, "usbd_detach") L(p_dev, "usbd_device_descriptor") L(p_parse, "usbd_parse_descriptors")
	memset(&cp, 0, sizeof cp); memset(&id, 0xff, sizeof id); memset(&fn, 0, sizeof fn);
	fn.nentries = _USBDI_NFUNCS; fn.insertion = ins; fn.removal = rem;
	cp.vusb = USB_VERSION; cp.vusbd = USBD_VERSION; cp.ident = &id; cp.funcs = &fn; cp.connect_wait = 3;
	rc = p_connect(&cp, &c);
	printf("usbd_connect rc=%d\n", rc);
	if (rc) return 2;
	for (;;) {
		unsigned now = ms();
		while (1) {
			int gone; unsigned at, key; usbd_device_instance_t i;
			pthread_mutex_lock(&mu);
			if (qt == qh) { pthread_mutex_unlock(&mu); break; }
			gone = q[qt % NQ].gone; at = q[qt % NQ].ms; i = q[qt % NQ].i; qt++;
			pthread_mutex_unlock(&mu);
			printf("t=%u %s bus=%u dev=%u gen=%u vid=%04x pid=%04x class=%02x/%02x/%02x config=%u if=%u alt=%u\n", at,
			    gone ? "REMOVED" : "ADDED", i.path, i.devno, i.generation, i.ident.vendor, i.ident.device,
			    i.ident.dclass, i.ident.subclass, i.ident.protocol, i.config, i.iface, i.alternate);
			key = (1u << 31) | ((unsigned)i.path << 24 & 0x7f000000u) | ((unsigned)i.devno << 16) | i.generation;
			if (!gone && key != last) { last = key; dump(c, &i); if (android && !apple) { apple = 2; apple_ms = at; printf("ANDROID device at t=%u\n", at); } }
			if (gone) last = 0;
			if (!gone && i.ident.vendor == APPLE && apple != 1) { apple = 1; apple_ms = at; printf("APPLE device at t=%u\n", at); }
		}
		if (apple ? now - apple_ms > after_s * 1000u : now > wait_s * 1000u) break;
		usleep(100000);
	}
	printf("usbwatch=%s lost=%u\n", apple == 1 ? "apple_seen" : apple ? "android_seen" : "no_apple", lost);
	fflush(stdout);
	/* usbd_disconnect() can block here; process exit closes the connection */
	_exit(apple ? 0 : 1);
}
