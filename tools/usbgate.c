/* SPDX-License-Identifier: GPL-3.0-only
 * usbgate: decides who gets a phone, without touching Audi's USB launcher.
 *
 * vdev-medialaunch starts "io-audio" and then "io-fs-media" by name for an iPhone. Both names
 * are links in the process manager's memory (gone after a restart). "usbgate on" points them
 * here. Started under one of those names:
 *   - for anything but a USB iPod/iPhone: becomes Audi's own program at once
 *   - for an iPhone while OWNER names a running program: waits quietly until the launcher
 *     stops it (phone unplugged or changed its USB mode), or until OWNER is gone: then it
 *     becomes Audi's own program after all, with the launcher's original arguments
 *   - for an iPhone otherwise: becomes Audi's own program at once. So a crash of ours
 *     leaves normal iPod playback.
 * usbgate on [PATH]|off|status; "on" changes both names or neither. PATH: where this program lies, when it
 * is not GATE: at the start of the MMI there is no RAM folder yet, but the disk is there. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/pathmgr.h>
#ifndef GATE
#define GATE "/fs/tmpfs/usbgate"
#endif
#define OWNER "/dev/shmem/usbgate.owner"   /* process number of our service */
#define LOG "/dev/shmem/usbgate.log"
static const struct { const char *name, *real; } N[2] = {
	{ "/usr/sbin/io-audio", "/mnt/ifs-root/usr/sbin/io-audio" },
	{ "/sbin/io-fs-media", "/mnt/ifs-root/sbin/io-fs-media" },
};
static char where[200] = GATE;            /* what the two names point to when the gate is on */
static volatile sig_atomic_t stop;
static void on_stop(int s) { stop = s; }
static void note(const char *what, const char *name, int argc, char **argv)
{
	char b[600]; int n, i, fd; struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	n = snprintf(b, sizeof b, "%ld.%03ld pid=%d %s %s", (long)t.tv_sec, t.tv_nsec / 1000000, (int)getpid(), name, what);
	for (i = 1; i < argc && n < 480; i++) n += snprintf(b + n, sizeof b - n, " %.90s", argv[i]);
	if (n > (int)sizeof b - 2) n = sizeof b - 2;
	b[n++] = '\n';
	fd = open(LOG, O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (fd >= 0) { if (write(fd, b, n) < 0) { } close(fd); }
}
static int owned(void)
{
	char b[24]; int fd = open(OWNER, O_RDONLY), n; long p;
	if (fd < 0) return 0;
	n = read(fd, b, sizeof b - 1); close(fd);
	if (n <= 0) return 0;
	b[n] = 0; p = strtol(b, NULL, 10);
	return p > 1 && (kill((pid_t)p, 0) == 0 || errno == EPERM);
}
static int is(int i, const char *want)
{
	char b[256]; int n = readlink(N[i].name, b, sizeof b - 1);
	if (n < 0) return 0;
	b[n] = 0; return !strcmp(b, want);
}
/* one of ours: a link to a program called usbgate, wherever it lies */
static int gated(int i)
{
	char b[256], *s; int n = readlink(N[i].name, b, sizeof b - 1);
	if (n <= 0) return 0;
	b[n] = 0; s = strrchr(b, '/');
	if (!s || strcmp(s, "/usbgate") || (size_t)n >= sizeof where) return 0;
	strcpy(where, b); return 1;
}
static int point(int i, const char *to)
{
	if (is(i, to)) return 0;
	if (pathmgr_unlink(N[i].name) == -1 && errno != ENOENT) return -1;
	if (pathmgr_symlink(to, N[i].name) == -1) return -1;
	return is(i, to) ? 0 : -1;
}
static int show(void)
{
	int i, on = 0;
	for (i = 0; i < 2; i++) { int g = gated(i); on += g; printf("%s=%s ", N[i].name, g ? "gate" : is(i, N[i].real) ? "audi" : "other"); }
	printf("owned=%d\n", owned());
	return on == 2 ? 0 : on ? 2 : 1;
}
static int gate(int i, int argc, char **argv)
{
	int k, ours = 0;
	gated(i);                              /* go on from the same file */
	for (k = 1; k < argc; k++)
		if (i ? strstr(argv[k], "-dipod,transport=usb") != NULL : strstr(argv[k], "ipod_mount=") != NULL) ours = 1;
	if (ours && owned()) {
		/* same process, own name: process lists must not show it as Audi's driver */
		char *h[4]; h[0] = "usbgate"; h[1] = "hold"; h[2] = i ? "io-fs-media" : "io-audio"; h[3] = NULL;
		note("holding", h[2], argc, argv);
		for (k = 0; k < argc && k < 30; k++) { char e[16]; sprintf(e, "GATE_ARG_%d", k); if (setenv(e, argv[k], 1)) break; }
		if (k != argc) { note("too_many_arguments", h[2], 0, NULL); execv(N[i].real, argv); return 127; }
		execv(where, h);
		note("exec_failed", where, 0, NULL);
	}
	if (ours) note("audi", i ? "io-fs-media" : "io-audio", argc, argv);
	execv(N[i].real, argv);
	note("exec_failed", N[i].real, 0, NULL);
	return 127;
}
static int hold(const char *name)
{
	char *v[31]; int i, n;
	struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = on_stop; sigemptyset(&a.sa_mask);
	sigaction(SIGTERM, &a, NULL); sigaction(SIGINT, &a, NULL); sigaction(SIGHUP, &a, NULL);
	sigprocmask(SIG_SETMASK, &a.sa_mask, NULL);    /* the launcher starts its drivers with signals blocked */
	i = !strcmp(name, N[1].name + 6);
	while (!stop) {
		sleep(2);
		if (stop || owned()) continue;
		/* sound first: the iPod file driver is told to use its device */
		if (i) sleep(3);
		if (stop || owned()) continue;
		for (n = 0; n < 30; n++) { char e[16]; sprintf(e, "GATE_ARG_%d", n); if (!(v[n] = getenv(e))) break; }
		v[n] = NULL;
		if (!n) break;
		note("handing_over", name, n, v);
		signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_DFL); signal(SIGHUP, SIG_DFL);
		execv(N[i].real, v);
		note("exec_failed", N[i].real, 0, NULL); break;
	}
	note("stopped", name, 0, NULL);
	return 0;
}
int main(int argc, char **argv)
{
	const char *b = strrchr(argv[0], '/'); int i;
	b = b ? b + 1 : argv[0];
	if (!strcmp(b, "io-audio")) return gate(0, argc, argv);
	if (!strcmp(b, "io-fs-media")) return gate(1, argc, argv);
	if (argc == 3 && !strcmp(argv[1], "hold")) return hold(argv[2]);
	if (argc == 2 && !strcmp(argv[1], "status")) return show();
	if (argc == 2 && !strcmp(argv[1], "off")) { int bad = 0; for (i = 0; i < 2; i++) if (point(i, N[i].real)) { printf("off %s: %s\n", N[i].name, strerror(errno)); bad = 1; } show(); return bad; }
	if ((argc == 2 || argc == 3) && !strcmp(argv[1], "on")) {
		if (argc == 3) {
			const char *s = strrchr(argv[2], '/');
			if (argv[2][0] != '/' || strlen(argv[2]) >= sizeof where || strcmp(s, "/usbgate")) { puts("PATH must be a whole path ending in /usbgate"); return 2; }
			strcpy(where, argv[2]);
		}
		if (access(where, X_OK)) { puts("gate program missing"); return 1; }
		for (i = 0; i < 2; i++) if (access(N[i].real, X_OK)) { printf("%s missing\n", N[i].real); return 1; }
		for (i = 0; i < 2; i++) if (point(i, where)) { printf("on %s: %s\n", N[i].name, strerror(errno)); while (i >= 0) { point(i, N[i].real); i--; } show(); return 1; }
		show(); return 0;
	}
	fprintf(stderr, "usbgate on|off|status\n"); return 2;
}
