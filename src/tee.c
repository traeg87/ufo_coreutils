#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define BUFSZ 65536

static int out_error_mode; /* 0 default, 1 warn, 2 warn-nopipe, 3 exit, 4 exit-nopipe */

static int write_one(int fd, const char *name, const char *buf, size_t len, int is_pipe)
{
    if (cu_write_all(fd, buf, len) < 0) {
        int e = errno;
        if ((out_error_mode == 2 || out_error_mode == 4) && is_pipe) return -1;
        cu_error(0, e, "%s", name);
        if (out_error_mode == 3 || out_error_mode == 4) return -2;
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
    signal(SIGPIPE, SIG_IGN);
    while ((opt = getopt(argc, argv, "aiO::p")) != -1) {
        switch (opt) {
        case 'a': append = 1; break;
        case 'i':
            signal(SIGINT, SIG_IGN);
            break;
        case 'p':
            out_error_mode = 2;
            break;
        case 'O':
            if (!optarg) out_error_mode = 1;
            else if (strcmp(optarg, "warn") == 0) out_error_mode = 1;
            else if (strcmp(optarg, "warn-nopipe") == 0) out_error_mode = 2;
            else if (strcmp(optarg, "exit") == 0) out_error_mode = 3;
            else if (strcmp(optarg, "exit-nopipe") == 0) out_error_mode = 4;
            else {
                cu_error(2, 0, "invalid argument '%s' for '--output-error'", optarg);
                return 2;
            }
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
        int fatal = 0;
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            status = 1;
            break;
        }
        if (n == 0) break;
        for (i = 0; i < (int)nfiles; i++) {
            struct stat st;
            int is_pipe = (fds[i] >= 0 && fstat(fds[i], &st) == 0 && S_ISFIFO(st.st_mode));
            if (fds[i] < 0) continue;
            {
                int r = write_one(fds[i], names[i], buf, (size_t)n, is_pipe);
                if (r != 0) {
                    if (!((out_error_mode == 2 || out_error_mode == 4) && is_pipe)) status = 1;
                    if (r == -2) fatal = 1;
                    if (fds[i] != STDOUT_FILENO) close(fds[i]);
                    fds[i] = -1;
                    active--;
                }
            }
        }
        if (fatal) break;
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
