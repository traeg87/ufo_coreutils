#include "cu.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int logical_pwd(void)
{
    const char *pwd = getenv("PWD");
    struct stat a, b;

    if (!pwd || pwd[0] != '/') return 0;
    /* Reject "." and ".." components. */
    {
        const char *p = pwd;
        while (*p) {
            const char *start;
            size_t len;
            while (*p == '/') p++;
            start = p;
            while (*p && *p != '/') p++;
            len = (size_t)(p - start);
            if ((len == 1 && start[0] == '.') ||
                (len == 2 && start[0] == '.' && start[1] == '.'))
                return 0;
        }
    }
    if (stat(pwd, &a) != 0 || stat(".", &b) != 0) return 0;
    if (a.st_dev != b.st_dev || a.st_ino != b.st_ino) return 0;
    if (puts(pwd) == EOF || (fflush(stdout) != 0 || ferror(stdout))) return -1;
    return 1;
}

int main(int argc, char **argv)
{
    int opt;
    int physical = 0;
    size_t cap = 256;
    char *buf;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "LP")) != -1) {
        switch (opt) {
        case 'L': physical = 0; break;
        case 'P': physical = 1; break;
        default: return 2;
        }
    }
    if (optind != argc) {
        cu_error(2, 0, "usage: pwd [-L|-P]");
        return 2;
    }
    if (!physical) {
        int r = logical_pwd();
        if (r == 1) return 0;
        if (r < 0) {
            cu_error(0, errno, "write error");
            return 1;
        }
    }
    for (;;) {
        buf = cu_xmalloc(cap);
        if (getcwd(buf, cap)) break;
        if (errno != ERANGE) {
            cu_error(0, errno, ".");
            free(buf);
            return 1;
        }
        free(buf);
        if (cap > (size_t)-1 / 2) {
            cu_error(0, ENOMEM, ".");
            return 1;
        }
        cap *= 2;
    }
    if (puts(buf) == EOF || (fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        return 1;
    }
    free(buf);
    return 0;
}
