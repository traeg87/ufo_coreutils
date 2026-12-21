#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define BUFSZ 65536

static int write_one(int fd, const char *name, const char *buf, size_t len)
{
    if (cu_write_all(fd, buf, len) < 0) {
        cu_error(0, errno, "%s", name);
        return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, append = 0, status = 0, i;
    char buf[BUFSZ];
    int *fds = NULL;
    const char **names = NULL;
    size_t nfiles = 0, cap = 0, active;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "ai")) != -1) {
        switch (opt) {
        case 'a': append = 1; break;
        case 'i':
            signal(SIGINT, SIG_IGN);
            break;
        default: return 2;
        }
    }
    for (i = optind; i < argc; i++) {
        int fd;
        int flags = O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC);
        fd = open(argv[i], flags, 0666);
        if (fd < 0) {
            cu_error(0, errno, "%s", argv[i]);
            status = 1;
            continue;
        }
        if (nfiles == cap) {
            cap = cap ? cap * 2 : 16;
            fds = cu_xrealloc(fds, cap * sizeof *fds);
            names = cu_xrealloc(names, cap * sizeof *names);
        }
        fds[nfiles] = fd;
        names[nfiles] = argv[i];
        nfiles++;
    }
    if (nfiles == 0 && optind == argc) {
        fds = cu_xrealloc(fds, sizeof *fds);
        names = cu_xrealloc(names, sizeof *names);
        fds[0] = STDOUT_FILENO;
        names[0] = "standard output";
        nfiles = 1;
    }
    active = nfiles;
    while (active > 0) {
        ssize_t n = read(STDIN_FILENO, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            status = 1;
            break;
        }
        if (n == 0) break;
        for (i = 0; i < (int)nfiles; i++) {
            if (fds[i] < 0) continue;
            if (write_one(fds[i], names[i], buf, (size_t)n) != 0) {
                status = 1;
                if (fds[i] != STDOUT_FILENO) close(fds[i]);
                fds[i] = -1;
                active--;
            }
        }
    }
    for (i = 0; i < (int)nfiles; i++) {
        if (fds[i] > STDOUT_FILENO) {
            if (close(fds[i]) != 0) {
                cu_error(0, errno, "%s", names[i]);
                status = 1;
            }
        }
    }
    free(fds);
    free(names);
    return status;
}
