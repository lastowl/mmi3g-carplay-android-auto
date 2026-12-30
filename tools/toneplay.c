/* toneplay.c - io-media trackplayer graph player with attach-output probe.
 * QNX SH4 userland tool (PCM-Forge stub-libc toolchain).
 *
 * usage: toneplay probe <sink>
 *        toneplay run <form> <dcmd_hex> <sink> <url> <seconds>
 *
 * form: 0 = devctlv 2 iov {int 1}{url}
 *       1 = devctlv 1 iov {url}
 *       2 = devctl  name string, info pointer
 */
extern int open(const char *path, int oflag, ...);
extern int close(int fd);
extern int printf(const char *fmt, ...);
extern int snprintf(char *buf, unsigned n, const char *fmt, ...);
extern int devctl(int fd, int dcmd, void *data, unsigned nbytes, int *info);
extern int devctlv(int fd, int dcmd, int ngroups, int nbytes, const void *iov,
                   const void *orvec, int *info);
extern unsigned strlen(const char *s);
extern void *memset(void *d, int c, unsigned n);
extern unsigned sleep(unsigned sec);
extern int getpid(void);
extern int unlink(const char *path);

typedef struct { void *base; unsigned len; } qiov_t;

#define Q_O_RDWR   000002
#define Q_O_CREAT  000400
#define Q_O_EXCL   002000

#define IOM_CREATE_INIT    0xc0040f00u
#define IOM_ATTACH_INPUT   0x80040f01u
#define IOM_PLAY           0x00000f06u
#define IOM_STOP           0x00000f07u
#define IOM_SET_SPEED      0x80040f0bu
#define IOM_SET_NOTIFY     0x80040f0cu
#define IOM_GET_ERROR      0x40100f11u  /* {u32 iom_errno, u32 value_type, u64 value} */
#define IOM_GET_STATUS     0x40180f09u  /* 24 bytes */
#define IOM_GET_TIME       0x40200f08u  /* 32 bytes */

/* io-media detail for the last failure on this graph; same call the stock
 * testapp-file makes after an EIO (5). */
static void show_error(int fd, const char *what, int rc)
{
    unsigned e[4];
    int r;
    if (rc == 0) return;
    memset(e, 0, sizeof e);
    r = devctl(fd, (int)IOM_GET_ERROR, e, sizeof e, 0);
    printf("%s FAILED rc=%d get_error_rc=%d iom_errno=0x%x value_type=%u value=0x%x:%x\n",
           what, rc, r, e[0], e[1], e[3], e[2]);
}

static void show_words(int fd, const char *what, unsigned dcmd, unsigned nbytes)
{
    unsigned w[8], i;
    int r;
    memset(w, 0, sizeof w);
    r = devctl(fd, (int)dcmd, w, nbytes, 0);
    printf("%s rc=%d", what, r);
    for (i = 0; i < nbytes / 4; i++) printf(" %x", w[i]);
    printf("\n");
}

static unsigned long long xstrtoull(const char *s)
{
    unsigned long long v = 0;
    int d;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        else break;
        v = v * 16 + (unsigned)d;
    }
    return v;
}

static int num(const char *s)
{
    int v = 0;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; }
    return v;
}

static int graph_seq;

static int make_graph(char *path, unsigned n)
{
    int fd, rc, one = 1, speed = 1000, notify = 1000;
    snprintf(path, n, "/dev/io-media/graphs/trackplayer/tone_%d_%d", getpid(), ++graph_seq);
    fd = open(path, Q_O_RDWR | Q_O_CREAT | Q_O_EXCL, 0626);
    if (fd < 0) return -1;
    rc = devctl(fd, (int)IOM_CREATE_INIT, &one, sizeof one, 0);
    if (rc != 0) { close(fd); unlink(path); return -1; }
    devctl(fd, (int)IOM_SET_SPEED, &speed, sizeof speed, 0);
    devctl(fd, (int)IOM_SET_NOTIFY, &notify, sizeof notify, 0);
    return fd;
}

static int attach_try(int fd, int form, unsigned dcmd, const char *sink, int *handle)
{
    qiov_t iov[2];
    int one = 1, id = -1, rc;

    if (form == 0) {
        memset(iov, 0, sizeof iov);
        iov[0].base = &one; iov[0].len = sizeof one;
        iov[1].base = (void *)sink; iov[1].len = strlen(sink) + 1;
        rc = devctlv(fd, (int)dcmd, 2, 0, iov, 0, &id);
    } else if (form == 1) {
        memset(iov, 0, sizeof iov);
        iov[0].base = (void *)sink; iov[0].len = strlen(sink) + 1;
        rc = devctlv(fd, (int)dcmd, 1, 0, iov, 0, &id);
    } else {
        rc = devctl(fd, (int)dcmd, (void *)sink, strlen(sink) + 1, &id);
    }
    if (rc == 0) *handle = id;
    return rc;
}

int main(int argc, char **argv)
{
    char path[128];
    int fd, rc, i, j, handle = -1;
    unsigned dcmd;
    unsigned long long fid = 1;
    qiov_t iov[2];
    const char *sink, *url;
    int seconds = 0;
    int form = 0, failed = 0;

    if (argc >= 3 && argv[1][0] == 'p' && argv[2] && argv[2][0]) {
        /* probe mode */
        static const unsigned small_sizes[] = { 4, 8, 0, 1, 2, 3, 5, 6, 7, 9, 10, 12, 16, 20, 24, 32, 48, 64,
                                                128, 256, 512, 1024 };
        static const unsigned dirs[] = { 0x8000u, 0xc000u, 0x4000u, 0x0000u };
        int tried = 0, found = 0;
        sink = argv[2];
        printf("probe sink=%s\n", sink);
        for (j = 0; j < 4 && !found; j++) {
            for (i = 0; i < (int)(sizeof small_sizes / sizeof small_sizes[0]) && !found; i++) {
                unsigned sz = small_sizes[i];
                int f;
                dcmd = ((unsigned)dirs[j] << 16) | (sz << 16) | 0x0f20u;
                for (f = 0; f < 3 && !found; f++) {
                    fd = make_graph(path, sizeof path);
                    if (fd < 0) { printf("probe: graph_create_failed\n"); return 2; }
                    rc = attach_try(fd, f, dcmd, sink, &handle);
                    tried++;
                    printf("probe form=%d dcmd=0x%x rc=%d\n", f, dcmd, rc);
                    if (rc == 5) show_error(fd, "probe", rc);
                    if (rc == 0) {
                        printf("PROBE_OK form=%d dcmd=0x%x size=%u handle=%d\n", f, dcmd, sz, handle);
                        found = 1;
                    }
                    close(fd);
                    unlink(path);
                }
            }
        }
        printf("probe done tried=%d found=%d\n", tried, found);
        return found ? 0 : 1;
    }

    if (argc < 7 || argv[1][0] != 'r') {
        printf("usage: toneplay probe <sink>\n       toneplay run <form> <dcmd_hex> <sink> <url> <seconds>\n");
        return 2;
    }
    form = num(argv[2]);
    dcmd = (unsigned)xstrtoull(argv[3]);
    sink = argv[4];
    url = argv[5];
    seconds = num(argv[6]);

    fd = make_graph(path, sizeof path);
    printf("graph=%s open=%d\n", path, fd);
    if (fd < 0) { printf("toneplay=graph_failed\n"); return 1; }

    rc = attach_try(fd, form, dcmd, sink, &handle);
    printf("attach_output form=%d dcmd=0x%x sink=%s rc=%d handle=%d\n", form, dcmd, sink, rc, handle);
    if (rc != 0) {
        show_error(fd, "attach_output", rc);
        printf("toneplay=attach_output_failed\n");
        close(fd); unlink(path);
        return 1;
    }

    memset(iov, 0, sizeof iov);
    iov[0].base = &fid; iov[0].len = sizeof fid;
    iov[1].base = (void *)url; iov[1].len = strlen(url) + 1;
    rc = devctlv(fd, (int)IOM_ATTACH_INPUT, 2, 0, iov, iov, 0);
    printf("attach_input url=%s rc=%d\n", url, rc);
    show_error(fd, "attach_input", rc);
    if (rc != 0) failed = 1;
    rc = devctl(fd, (int)IOM_PLAY, 0, 0, 0);
    printf("play rc=%d sleep=%d\n", rc, seconds);
    show_error(fd, "play", rc);
    if (rc != 0) failed = 1;
    if (seconds > 2) {
        sleep(2);
        show_words(fd, "status@2s", IOM_GET_STATUS, 24);
        show_words(fd, "time@2s", IOM_GET_TIME, 32);
        seconds -= 2;
    }
    if (seconds > 0) sleep((unsigned)seconds);
    show_words(fd, "time@end", IOM_GET_TIME, 32);
    rc = devctl(fd, (int)IOM_STOP, 0, 0, 0);
    printf("stop rc=%d\n", rc);
    close(fd); unlink(path);
    printf("toneplay=%s\n", failed ? "play_failed" : "done");
    return failed;
}
