#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int sum_fd(int fd, const char *name, int sysv)
{
    static unsigned char buf[65536];
    unsigned long long total = 0, blocks;
    unsigned long bsd = 0, sys = 0;
    ssize_t n;

    for (;;) {
        ssize_t i;
        n = read(fd, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "%s: read error", name ? name : "standard input");
            return -1;
        }
        if (n == 0) break;
        total += (unsigned long long)n;
        if (sysv) {
            for (i = 0; i < n; i++) {
                sys += buf[i];
                if (sys > 0xffffu) {
                    sys = (sys & 0xffffu) + (sys >> 16);
                }
            }
        } else {
            for (i = 0; i < n; i++) {
                bsd = (bsd >> 1) | ((bsd & 1) << 15);
                bsd = (bsd + buf[i]) & 0xffffu;
            }
        }
    }
    if (sysv) {
        while (sys >> 16) sys = (sys & 0xffffu) + (sys >> 16);
        blocks = (total + 511) / 512;
        printf("%lu %llu", sys & 0xffffu, blocks);
    } else {
        blocks = (total + 1023) / 1024;
        printf("%5lu %5llu", bsd & 0xffffu, blocks);
    }
    if (name) printf(" %s", name);
    putchar('\n');
    return 0;
}

int main(int argc, char **argv)
{
    int opt, sysv = 0, status = 0, i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "rs")) != -1) {
        switch (opt) {
        case 'r': sysv = 0; break;
        case 's': sysv = 1; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        if (sum_fd(STDIN_FILENO, NULL, sysv) != 0) status = 1;
    } else {
        for (i = optind; i < argc; i++) {
            int fd;
            if (strcmp(argv[i], "-") == 0) {
                if (sum_fd(STDIN_FILENO, NULL, sysv) != 0) status = 1;
                continue;
            }
            fd = open(argv[i], O_RDONLY);
            if (fd < 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
            if (sum_fd(fd, argv[i], sysv) != 0) status = 1;
            if (close(fd) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
