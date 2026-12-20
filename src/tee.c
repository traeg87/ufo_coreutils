#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#define MAX_FILES 1024
#define BUFSZ 65536

static int fds[MAX_FILES];
static const char *names[MAX_FILES];
static int nfiles;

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
        if (strcmp(argv[i], "-") == 0) {
            fd = STDOUT_FILENO;
        } else {
            fd = open(argv[i], flags, 0666);
            if (fd < 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
        }
        if (nfiles < MAX_FILES) {
            fds[nfiles] = fd;
            names[nfiles] = argv[i];
            nfiles++;
        } else {
            cu_error(0, 0, "too many files");
            if (fd != STDOUT_FILENO) close(fd);
            status = 1;
        }
    }
    if (nfiles == 0 && optind == argc) {
        fds[0] = STDOUT_FILENO;
        names[0] = "standard output";
        nfiles = 1;
    }
    for (;;) {
        ssize_t n = read(STDIN_FILENO, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            status = 1;
            break;
        }
        if (n == 0) break;
        for (i = 0; i < nfiles; i++) {
            if (fds[i] < 0) continue;
            if (write_one(fds[i], names[i], buf, (size_t)n) != 0) {
                status = 1;
                if (fds[i] == STDOUT_FILENO) {
                    /* Keep draining stdin? No: output is gone. */
                    goto done;
                }
                if (fds[i] != STDOUT_FILENO) close(fds[i]);
                fds[i] = -1;
            }
        }
    }
done:
    for (i = 0; i < nfiles; i++) {
        if (fds[i] > STDOUT_FILENO) {
            if (close(fds[i]) != 0) {
                cu_error(0, errno, "%s", names[i]);
                status = 1;
            }
        }
    }
    return status;
}
