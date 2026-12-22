#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int verbose_flag;

static int remove_parents(const char *arg)
{
    char *p = cu_xstrdup(arg);
    size_t len = strlen(p);

    while (len > 1 && p[len - 1] == '/') p[--len] = '\0';
    for (;;) {
        if (rmdir(p) != 0) {
            cu_error(0, errno, "failed to remove '%s'", p);
            free(p);
            return -1;
        }
        if (verbose_flag) printf("rmdir: removing directory, '%s'\n", p);
        while (len > 1 && p[len - 1] == '/') p[--len] = '\0';
        {
            char *slash = strrchr(p, '/');
            if (!slash) break;
            if (slash == p) {
                /* Keep root "/" out of -p removal. */
                break;
            }
            *slash = '\0';
            len = strlen(p);
        }
    }
    free(p);
    return 0;
}

int main(int argc, char **argv)
{
    int opt, parents = 0, status = 0;
    int i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "pv")) != -1) {
        switch (opt) {
        case 'p': parents = 1; break;
        case 'v': verbose_flag = 1; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        cu_error(2, 0, "usage: rmdir [-p] directory...");
        return 2;
    }
    for (i = optind; i < argc; i++) {
        if (parents) {
            if (remove_parents(argv[i]) != 0) status = 1;
        } else if (rmdir(argv[i]) != 0) {
            cu_error(0, errno, "failed to remove '%s'", argv[i]);
            status = 1;
        } else if (verbose_flag) {
            printf("rmdir: removing directory, '%s'\n", argv[i]);
        }
    }
    return status;
}
