/* Release display numbers left behind by a closed program.
 * Audi's screen manager keeps them after the program has gone, and then
 * refuses the next program that asks for the same number.
 * usage: displayfree ID...      release these numbers
 *        displayfree -show ID   wait (2 minutes at most) until a new program
 *                               has registered ID, then put it on the screen
 * Memory only: a restart resets everything. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
extern int devctl(int fd, int cmd, void *data, size_t size, int *info);
#define DISPLAY_RELEASE ((int)0x80040501u) /* to device, 4 bytes: display number */
#define DISPLAY_SHOW ((int)0x800c0505u)    /* to device: screen, count, numbers */
#define DISPLAY_SIZE ((int)0xc00c050cu)    /* both ways: number, width, height */

static int show(int fd, int id)
{
	int i, rc = -1, s[3];
	for (i = 0; i < 120; i++) {
		s[0] = id; s[1] = s[2] = 0;
		rc = devctl(fd, DISPLAY_SIZE, s, sizeof s, NULL);
		if (!rc && s[1] > 0 && s[2] > 0) break;
		sleep(1);
	}
	if (i == 120) { printf("displayshow id=%d never_registered rc=%d\n", id, rc); return 1; }
	printf("displayshow id=%d size=%dx%d after=%d\n", id, s[1], s[2], i);
	s[0] = 0; s[1] = 1; s[2] = id;
	rc = devctl(fd, DISPLAY_SHOW, s, sizeof s, NULL);
	printf("displayshow id=%d rc=%d\n", id, rc);
	return rc != 0;
}

int main(int argc, char **argv)
{
	int i, bad = 0, fd = open("/dev/layermanager", O_RDWR);
	if (fd < 0) { printf("displayfree=no_manager errno=%d\n", errno); return 2; }
	if (argc == 3 && !strcmp(argv[1], "-show")) {
		bad = show(fd, atoi(argv[2]));
		close(fd);
		return bad;
	}
	for (i = 1; i < argc; i++) {
		int id = atoi(argv[i]), rc = devctl(fd, DISPLAY_RELEASE, &id, sizeof id, NULL);
		printf("displayfree id=%d rc=%d\n", id, rc);
		if (rc) bad = 1;
	}
	close(fd);
	return bad;
}
