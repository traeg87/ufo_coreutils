#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define BUFSZ 65536

static int read_chunk(FILE *fp, unsigned char *buf, size_t *len, const char *name)
{
    *len = fread(buf, 1, BUFSZ, fp);
    if (*len == 0 && ferror(fp)) {
        cu_error(0, errno, "%s: read error", name);
        return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, mode = 0; /* 0 default, 'l' list, 's' silent */
    const char *n1, *n2;
    FILE *f1, *f2;
    unsigned char b1[BUFSZ], b2[BUFSZ];
    size_t l1 = 0, l2 = 0, i1 = 0, i2 = 0;
    long long byte_no = 0, line = 1;
    int differs = 0, eof1 = 0, eof2 = 0, status = 0;
    char *linebuf = NULL;
    size_t linecap = 0;
    ssize_t ll;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "ls")) != -1) {
        switch (opt) {
        case 'l': mode = 'l'; break;
        case 's': mode = 's'; break;
        default: return 2;
        }
    }
    if (argc - optind != 2) {
        cu_error(2, 0, "usage: cmp [-l|-s] file1 file2");
        return 2;
    }
    n1 = argv[optind];
    n2 = argv[optind + 1];
    f1 = strcmp(n1, "-") == 0 ? stdin : fopen(n1, "rb");
    f2 = strcmp(n2, "-") == 0 ? stdin : fopen(n2, "rb");
    if (!f1) { cu_error(0, errno, "%s", n1); return 2; }
    if (!f2) { cu_error(0, errno, "%s", n2); if (f1 != stdin) fclose(f1); return 2; }

    for (;;) {
        if (i1 == l1 && !eof1) {
            if (read_chunk(f1, b1, &l1, n1) != 0) { status = 2; break; }
            i1 = 0;
            if (l1 == 0) eof1 = 1;
        }
        if (i2 == l2 && !eof2) {
            if (read_chunk(f2, b2, &l2, n2) != 0) { status = 2; break; }
            i2 = 0;
            if (l2 == 0) eof2 = 1;
        }
        if (eof1 && eof2) break;
        if (eof1 || eof2) {
            if (mode != 's') {
                if (eof1)
                    fprintf(stderr, "%s: EOF on %s after byte %lld, line %lld\n",
                            cu_prog, n1, byte_no, line);
                else
                    fprintf(stderr, "%s: EOF on %s after byte %lld, line %lld\n",
                            cu_prog, n2, byte_no, line);
            }
            differs = 1;
            break;
        }
        byte_no++;
        if (b1[i1] != b2[i2]) {
            differs = 1;
            if (mode == 0) {
                printf("%s %s differ: byte %lld, line %lld\n", n1, n2, byte_no, line);
                break;
            }
            if (mode == 'l')
                printf("%lld %o %o\n", byte_no, b1[i1], b2[i2]);
        }
        if (b1[i1] == '\n') line++;
        i1++;
        i2++;
    }
    if (f1 != stdin) fclose(f1);
    if (f2 != stdin) fclose(f2);
    free(linebuf);
    (void)ll; (void)linecap;
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 2; }
    if (status) return status;
    return differs ? 1 : 0;
}
