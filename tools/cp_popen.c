/* popen/pclose for reading a command's output ("r" only). QNX 6.3 has them only
 * in the static libc, which we do not have. Uses spawnp, so no fork() from a
 * threaded process. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <pthread.h>
#include <sys/wait.h>
#define N 8
static struct { FILE *f; pid_t pid; } tab[N];
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
FILE *popen(const char *cmd, const char *mode)
{
	int p[2], map[3], i;
	struct inheritance in;
	char *av[4];
	FILE *f;
	pid_t pid;
	if (!cmd || !mode || strcmp(mode, "r")) { errno = EINVAL; return NULL; }
	if (pipe(p)) return NULL;
	fcntl(p[0], F_SETFD, FD_CLOEXEC);
	f = fdopen(p[0], "r");
	if (!f) { close(p[0]); close(p[1]); return NULL; }
	pthread_mutex_lock(&mu);
	for (i = 0; i < N && tab[i].f; i++) ;
	if (i == N) { pthread_mutex_unlock(&mu); fclose(f); close(p[1]); errno = EMFILE; return NULL; }
	av[0] = "sh"; av[1] = "-c"; av[2] = (char *)cmd; av[3] = NULL;
	map[0] = 0; map[1] = p[1]; map[2] = 2;
	memset(&in, 0, sizeof in);
	pid = spawn("/bin/sh", 3, map, &in, av, NULL);
	if (pid == -1) { int e = errno; pthread_mutex_unlock(&mu); fclose(f); close(p[1]); errno = e; return NULL; }
	tab[i].f = f; tab[i].pid = pid;
	pthread_mutex_unlock(&mu);
	close(p[1]);
	return f;
}
int pclose(FILE *f)
{
	int i, st = -1;
	pid_t pid = -1;
	pthread_mutex_lock(&mu);
	for (i = 0; i < N; i++) if (f && tab[i].f == f) { pid = tab[i].pid; tab[i].f = NULL; break; }
	pthread_mutex_unlock(&mu);
	if (pid == -1) { errno = ECHILD; return -1; }
	fclose(f);
	while (waitpid(pid, &st, 0) == -1) if (errno != EINTR) return -1;
	return st;
}
