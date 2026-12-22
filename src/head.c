#include "cu.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* kind: 0 = first N, 1 = from N, 2 = all but last N */
static int head_lines(FILE *fp, const char *name, long long n, int kind, int zero)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    long long idx = 0;
    int status = 0;

    if (kind == 1 && n <= 1) kind = 0;
    if (kind == 2) {
        if (n <= 0) {
            while ((len = getdelim(&line, &cap, zero ? '\0' : '\n', fp)) >= 0)
                if (fwrite(line, 1, (size_t)len, stdout) != (size_t)len) {
                    cu_error(0, errno, "write error");
                    free(line);
                    return 1;
                }
            goto out;
        }
        {
            unsigned long long ulimit = (unsigned long long)n;
            size_t limit = ulimit > (unsigned long long)SIZE_MAX ? SIZE_MAX : (size_t)ulimit;
            char **ring = NULL;
            size_t *rlens = NULL;
            size_t rcap = 0, total = 0, k;
            while ((len = getdelim(&line, &cap, zero ? '\0' : '\n', fp)) >= 0) {
                if (rcap < limit && total == rcap) {
                    size_t ncap = rcap ? rcap * 2 : 16;
                    if (ncap > limit || ncap < rcap) ncap = limit;
                    ring = cu_xrealloc(ring, ncap * sizeof *ring);
                    rlens = cu_xrealloc(rlens, ncap * sizeof *rlens);
                    memset(ring + rcap, 0, (ncap - rcap) * sizeof *ring);
                    rcap = ncap;
                }
                if (total < rcap) {
                    ring[total] = cu_xmalloc((size_t)len);
                    memcpy(ring[total], line, (size_t)len);
                    rlens[total] = (size_t)len;
                    total++;
                } else if (rcap > 0) {
                    size_t slot = total % rcap;
                    if (fwrite(ring[slot], 1, rlens[slot], stdout) != rlens[slot]) {
                        cu_error(0, errno, "write error");
                        for (k = 0; k < rcap; k++) free(ring[k]);
                        free(ring); free(rlens); free(line);
                        return 1;
                    }
                    free(ring[slot]);
                    ring[slot] = cu_xmalloc((size_t)len);
                    memcpy(ring[slot], line, (size_t)len);
                    rlens[slot] = (size_t)len;
                    total++;
                }
            }
            if (ferror(fp)) { cu_error(0, errno, "%s: read error", name); status = 1; }
            for (k = 0; k < rcap; k++) free(ring[k]);
            free(ring); free(rlens);
        }
        goto out;
    }
    if (kind == 0 && n == 0) goto out;
    while ((len = getdelim(&line, &cap, zero ? '\0' : '\n', fp)) >= 0) {
        idx++;
        if (kind == 0 && idx > n) break;
        if (kind == 1 && idx < n) continue;
        if (fwrite(line, 1, (size_t)len, stdout) != (size_t)len) {
            cu_error(0, errno, "write error");
            free(line);
            return 1;
        }
    }
    if (ferror(fp)) { cu_error(0, errno, "%s: read error", name); status = 1; }
out:
    free(line);
    return status;
}

static int head_bytes(FILE *fp, const char *name, long long n, int kind)
{
    char chunk[65536];
    int status = 0;

    if (kind == 1 && n <= 1) kind = 0;
    if (kind == 0) {
        while (n > 0) {
            size_t want = (n < (long long)sizeof chunk) ? (size_t)n : sizeof chunk;
            size_t got = fread(chunk, 1, want, fp);
            if (got == 0) break;
            if (fwrite(chunk, 1, got, stdout) != got) {
                cu_error(0, errno, "write error");
                return 1;
            }
            n -= (long long)got;
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", name); status = 1; }
        return status;
    }
    if (kind == 1) {
        long long skip = n - 1;
        while (skip > 0) {
            size_t want = (skip < (long long)sizeof chunk) ? (size_t)skip : sizeof chunk;
            size_t got = fread(chunk, 1, want, fp);
            if (got == 0) break;
            skip -= (long long)got;
        }
        for (;;) {
            size_t got = fread(chunk, 1, sizeof chunk, fp);
            if (got == 0) break;
            if (fwrite(chunk, 1, got, stdout) != got) {
                cu_error(0, errno, "write error");
                return 1;
            }
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", name); status = 1; }
        return status;
    }
    /* kind == 2: all but last N bytes. */
    if (n <= 0) {
        for (;;) {
            size_t got = fread(chunk, 1, sizeof chunk, fp);
            if (got == 0) break;
            if (fwrite(chunk, 1, got, stdout) != got) {
                cu_error(0, errno, "write error");
                return 1;
            }
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", name); status = 1; }
        return status;
    }
    {
        unsigned long long uk = (unsigned long long)n;
        size_t keep = uk > (unsigned long long)SIZE_MAX ? SIZE_MAX : (size_t)uk;
        char *buf = NULL;
        size_t qlen = 0, qcap = 0;
        for (;;) {
            size_t got = fread(chunk, 1, sizeof chunk, fp);
            size_t need;
            if (got == 0) break;
            need = qlen + got;
            if (need < qlen) { cu_error(0, ENOMEM, "buffer overflow"); free(buf); return 1; }
            if (need > qcap) {
                size_t ncap = qcap ? qcap : 65536;
                while (ncap < need) {
                    if (ncap > SIZE_MAX / 2) { ncap = need; break; }
                    ncap *= 2;
                }
                buf = cu_xrealloc(buf, ncap);
                qcap = ncap;
            }
            memcpy(buf + qlen, chunk, got);
            qlen += got;
            if (qlen > keep) {
                size_t out = qlen - keep;
                if (fwrite(buf, 1, out, stdout) != out) {
                    cu_error(0, errno, "write error");
                    free(buf);
                    return 1;
                }
                memmove(buf, buf + out, keep);
                qlen = keep;
            }
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", name); status = 1; }
        free(buf);
    }
    return status;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    long long n = 10;
    int kind = 0;
    int byte_mode = 0;
    int quiet = 0, verbose = 0, zero = 0;
    int nfiles;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "c:n:qvz")) != -1) {
        switch (opt) {
        case 'c':
        case 'n': {
            const char *arg = optarg;
            long long v;
            int k = 0;
            if (*arg == '-') { k = 2; arg++; }
            else if (*arg == '+') { k = 1; arg++; }
            if (cu_parse_ll(arg, &v) != 0 || v < 0) {
                cu_error(2, 0, "invalid number: '%s'", optarg);
                return 2;
            }
            n = v;
            kind = k;
            byte_mode = (opt == 'c');
            break;
        }
        case 'q': quiet = 1; break;
        case 'v': verbose = 1; break;
        case 'z': zero = 1; break;
        default: return 2;
        }
    }
    nfiles = argc - optind;
    if (nfiles == 0) {
        return byte_mode ? head_bytes(stdin, "standard input", n, kind)
                         : head_lines(stdin, "standard input", n, kind, zero);
    }
    for (i = optind; i < argc; i++) {
        FILE *fp;
        const char *name = argv[i];
        if (strcmp(argv[i], "-") == 0) {
            fp = stdin;
            name = "standard input";
        } else {
            fp = fopen(argv[i], "rb");
            if (!fp) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
        }
        if (!quiet && (nfiles > 1 || verbose)) {
            if (i > optind) putchar('\n');
            printf("==> %s <==\n", name);
        }
        if ((byte_mode ? head_bytes(fp, name, n, kind)
                       : head_lines(fp, name, n, kind, zero)) != 0) status = 1;
        if (fp != stdin && fclose(fp) != 0) {
            cu_error(0, errno, "%s", argv[i]);
            status = 1;
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
