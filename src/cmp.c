#include "cu.h"

#include <ctype.h>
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

static int discard_bytes(FILE *fp, long long n, const char *name)
{
    unsigned char buf[BUFSZ];
    while (n > 0) {
        size_t want = n < (long long)sizeof buf ? (size_t)n : sizeof buf;
        size_t got = fread(buf, 1, want, fp);
        if (got == 0) {
            if (ferror(fp)) {
                cu_error(0, errno, "%s: read error", name);
                return -1;
            }
            break;
        }
        n -= (long long)got;
    }
    return 0;
}

static const char *byte_repr(unsigned char c, char *buf)
{
    if (isprint(c)) {
        buf[0] = (char)c; buf[1] = '\0';
    } else if (c < 0x20) {
        buf[0] = '^'; buf[1] = (char)(c + 64); buf[2] = '\0';
    } else if (c == 0x7f) {
        strcpy(buf, "^?");
    } else {
        buf[0] = 'M'; buf[1] = '-'; c &= 0x7f;
        if (c < 0x20) { buf[2] = '^'; buf[3] = (char)(c + 64); buf[4] = '\0'; }
        else if (c == 0x7f) { strcpy(buf + 2, "^?"); }
        else { buf[2] = (char)c; buf[3] = '\0'; }
    }
    return buf;
}

int main(int argc, char **argv)
{
    int opt, mode = 0; /* 0 default, 'l' list, 's' silent */
    int print_chars = 0;
    long long limit = -1;
    long long skip1 = 0, skip2 = 0;
    const char *n1, *n2;
    FILE *f1, *f2;
    unsigned char b1[BUFSZ], b2[BUFSZ];
    size_t l1 = 0, l2 = 0, i1 = 0, i2 = 0;
    long long byte_no = 0, line = 1, compared = 0;
    int differs = 0, eof1 = 0, eof2 = 0, status = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "lsbi:n:")) != -1) {
        switch (opt) {
        case 'l': mode = 'l'; break;
        case 's': mode = 's'; break;
        case 'b': print_chars = 1; break;
        case 'i': {
            const char *s = optarg, *colon = strchr(s, ':');
            char *part = colon ? cu_xstrndup(s, (size_t)(colon - s)) : cu_xstrdup(s);
            if (cu_parse_ll(part, &skip1) != 0 || skip1 < 0) {
                cu_error(2, 0, "invalid --ignore-initial value '%s'", optarg);
                free(part);
                return 2;
            }
            free(part);
            if (colon) {
                if (cu_parse_ll(colon + 1, &skip2) != 0 || skip2 < 0) {
                    cu_error(2, 0, "invalid --ignore-initial value '%s'", optarg);
                    return 2;
                }
            } else {
                skip2 = skip1;
            }
            break;
        }
        case 'n':
            if (cu_parse_ll(optarg, &limit) != 0 || limit < 0) {
                cu_error(2, 0, "invalid --bytes value '%s'", optarg);
                return 2;
            }
            break;
        default: return 2;
        }
    }
    if (argc - optind != 2) {
        cu_error(2, 0, "usage: cmp [-l|-s] [-b] [-i SKIP1[:SKIP2]] [-n LIMIT] file1 file2");
        return 2;
    }
    n1 = argv[optind];
    n2 = argv[optind + 1];
    f1 = strcmp(n1, "-") == 0 ? stdin : fopen(n1, "rb");
    f2 = strcmp(n2, "-") == 0 ? stdin : fopen(n2, "rb");
    if (!f1) { cu_error(0, errno, "%s", n1); return 2; }
    if (!f2) { cu_error(0, errno, "%s", n2); if (f1 != stdin) fclose(f1); return 2; }
    if (skip1 && discard_bytes(f1, skip1, n1) != 0) status = 2;
    if (skip2 && discard_bytes(f2, skip2, n2) != 0) status = 2;

    while (status == 0 && (limit < 0 || compared < limit)) {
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
        compared++;
        if (b1[i1] != b2[i2]) {
            differs = 1;
            if (mode == 0) {
                printf("%s %s differ: byte %lld, line %lld", n1, n2, byte_no, line);
                if (print_chars) {
                    char r1[8], r2[8];
                    printf(" is %3o %s %3o %s", b1[i1], byte_repr(b1[i1], r1),
                           b2[i2], byte_repr(b2[i2], r2));
                }
                putchar('\n');
                if (!print_chars) break;
            } else if (mode == 'l') {
                if (print_chars) {
                    char r1[8], r2[8];
                    printf("%lld %3o %-4s %3o %s\n", byte_no, b1[i1], byte_repr(b1[i1], r1),
                           b2[i2], byte_repr(b2[i2], r2));
                } else {
                    printf("%lld %o %o\n", byte_no, b1[i1], b2[i2]);
                }
            }
        }
        if (b1[i1] == '\n') line++;
        i1++;
        i2++;
    }
    if (f1 != stdin) fclose(f1);
    if (f2 != stdin) fclose(f2);
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 2; }
    if (status) return status;
    return differs ? 1 : 0;
}
