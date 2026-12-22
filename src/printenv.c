#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

static int emit(const char *s, size_t n, char sep)
{
    if (fwrite(s, 1, n, stdout) != n || putchar(sep) == EOF) return -1;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, zero = 0, status = 0, i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "0")) != -1) {
        switch (opt) {
        case '0': zero = 1; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        char **e;
        for (e = environ; e && *e; e++) {
            if (emit(*e, strlen(*e), zero ? '\0' : '\n') != 0) {
                cu_error(0, errno, "write error");
                return 1;
            }
        }
    } else {
        for (i = optind; i < argc; i++) {
            char *v = getenv(argv[i]);
            if (!v) {
                status = 1;
                continue;
            }
            if (emit(v, strlen(v), zero ? '\0' : '\n') != 0) {
                cu_error(0, errno, "write error");
                return 1;
            }
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
