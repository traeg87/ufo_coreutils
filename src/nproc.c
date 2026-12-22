#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    long n;
    long ignore = 0;
    int i = 1, endopts = 0;

    cu_init(argv[0]);
    for (; i < argc; i++) {
        const char *a = argv[i];
        if (!endopts && strcmp(a, "--") == 0) { endopts = 1; continue; }
        if (!endopts && strcmp(a, "--all") == 0) continue;
        if (!endopts && strncmp(a, "--ignore=", 9) == 0) {
            char *end;
            errno = 0;
            ignore = strtol(a + 9, &end, 10);
            if (errno || end == a + 9 || *end || ignore < 0) {
                cu_error(2, 0, "invalid number of processors: '%s'", a + 9);
                return 2;
            }
            continue;
        }
        if (!endopts && strcmp(a, "--ignore") == 0) {
            char *end;
            if (i + 1 >= argc) { cu_error(2, 0, "--ignore requires an argument"); return 2; }
            errno = 0;
            ignore = strtol(argv[++i], &end, 10);
            if (errno || *end || ignore < 0) { cu_error(2, 0, "invalid number of processors"); return 2; }
            continue;
        }
        if (!endopts && a[0] == '-' && a[1] != '\0') {
            cu_error(2, 0, "unrecognized option '%s'", a);
            return 2;
        }
        cu_error(2, 0, "extra operand '%s'", a);
        return 2;
    }
    n = sysconf(_SC_NPROCESSORS_ONLN);
    if (n < 1) n = 1;
    n -= ignore;
    if (n < 1) n = 1;
    printf("%ld\n", n);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        return 1;
    }
    return 0;
}
