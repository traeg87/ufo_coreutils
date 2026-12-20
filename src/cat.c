#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#define BUFSZ 65536

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    char buf[BUFSZ];

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "u")) != -1) {
        switch (opt) {
        case 'u': break; /* Unbuffered: we already use raw I/O. */
        default: return 2;
        }
    }
    if (optind == argc) {
        static char *stdin_args[] = { "-", NULL };
        argv = stdin_args;
        argc = 1;
        optind = 0;
    }
    for (i = optind; i < argc; i++) {
        int fd;
        int is_stdin = (strcmp(argv[i], "-") == 0);
        if (is_stdin) {
            fd = STDIN_FILENO;
        } else {
            fd = open(argv[i], O_RDONLY);
            if (fd < 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
        }
        for (;;) {
            ssize_t n = read(fd, buf, sizeof buf);
            if (n < 0) {
                if (errno == EINTR) continue;
                cu_error(0, errno, "%s", is_stdin ? "-" : argv[i]);
                status = 1;
                break;
            }
            if (n == 0) break;
            if (cu_write_all(STDOUT_FILENO, buf, (size_t)n) < 0) {
                cu_error(0, errno, "write error");
                return 1;
            }
        }
        if (!is_stdin && close(fd) != 0) {
            cu_error(0, errno, "%s", argv[i]);
            status = 1;
        }
    }
    return status;
}
