#include "cu.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int opt, newline = 1;
    const char *path;
    size_t cap = 256;
    char *buf;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "n")) != -1) {
        switch (opt) {
        case 'n': newline = 0; break;
        default: return 2;
        }
    }
    if (optind + 1 != argc) {
        cu_error(2, 0, "usage: readlink [-n] file");
        return 2;
    }
    path = argv[optind];
    for (;;) {
        ssize_t n;
        buf = cu_xmalloc(cap);
        n = readlink(path, buf, cap);
        if (n < 0) {
            cu_error(0, errno, "%s", path);
            free(buf);
            return 1;
        }
        if ((size_t)n < cap) {
            if (cu_write_all(STDOUT_FILENO, buf, (size_t)n) < 0) {
                cu_error(0, errno, "write error");
                free(buf);
                return 1;
            }
            if (newline && cu_write_all(STDOUT_FILENO, "\n", 1) < 0) {
                cu_error(0, errno, "write error");
                free(buf);
                return 1;
            }
            free(buf);
            return 0;
        }
        free(buf);
        if (cap > (size_t)-1 / 2) {
            cu_error(0, ENAMETOOLONG, "%s", path);
            return 1;
        }
        cap *= 2;
    }
}
