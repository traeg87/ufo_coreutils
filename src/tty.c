#include "cu.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int silent = 0;
    int opt;
    char *name = NULL;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "s")) != -1) {
        switch (opt) {
        case 's': silent = 1; break;
        default: return 2;
        }
    }
    if (optind != argc) {
        cu_error(2, 0, "usage: tty [-s]");
        return 2;
    }
    if (isatty(STDIN_FILENO)) name = ttyname(STDIN_FILENO);
    if (!name) {
        if (!silent) {
            puts("not a tty");
            fflush(stdout);
        }
        return 1;
    }
    if (!silent) {
        puts(name);
        if ((fflush(stdout) != 0 || ferror(stdout))) {
            cu_error(0, errno, "write error");
            return 1;
        }
    }
    return 0;
}
