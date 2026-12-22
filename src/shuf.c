#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

struct lines {
    char **v;
    size_t *len;
    size_t n, cap;
};

static void add_line(struct lines *l, const char *s, size_t len)
{
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 64;
        l->v = cu_xrealloc(l->v, l->cap * sizeof *l->v);
        l->len = cu_xrealloc(l->len, l->cap * sizeof *l->len);
    }
    l->v[l->n] = cu_xmalloc(len + 1);
    memcpy(l->v[l->n], s, len);
    l->v[l->n][len] = '\0';
    l->len[l->n] = len;
    l->n++;
}

static void free_lines(struct lines *l)
{
    size_t i;
    for (i = 0; i < l->n; i++) free(l->v[i]);
    free(l->v);
    free(l->len);
}

static int parse_u64(const char *s, uint64_t *out)
{
    uint64_t v = 0;
    const unsigned char *p = (const unsigned char *)s;
    if (*p == '\0') return -1;
    while (*p) {
        unsigned d;
        if (*p < '0' || *p > '9') return -1;
        d = (unsigned)(*p - '0');
        if (v > (UINT64_MAX - d) / 10u) return -1;
        v = v * 10u + d;
        p++;
    }
    *out = v;
    return 0;
}

static int read_lines(FILE *fp, int delim, struct lines *out)
{
    char *buf = NULL;
    size_t cap = 0;
    ssize_t n;
    while ((n = getdelim(&buf, &cap, delim, fp)) >= 0) {
        size_t len = (size_t)n;
        if (len > 0 && buf[len - 1] == (char)delim) len--;
        add_line(out, buf, len);
    }
    free(buf);
    if (ferror(fp)) return -1;
    return 0;
}

struct rng {
    FILE *fp;
    const char *path;
    int own;
};

static int rng_open(struct rng *r, const char *path)
{
    r->path = path ? path : "/dev/urandom";
    r->fp = fopen(r->path, "rb");
    r->own = 1;
    if (!r->fp) return -1;
    return 0;
}

static int rng_read(struct rng *r, uint64_t *val)
{
    unsigned char b[8];
    size_t n = fread(b, 1, sizeof b, r->fp);
    if (n != sizeof b) return -1;
    *val = ((uint64_t)b[0]) | ((uint64_t)b[1] << 8) |
           ((uint64_t)b[2] << 16) | ((uint64_t)b[3] << 24) |
           ((uint64_t)b[4] << 32) | ((uint64_t)b[5] << 40) |
           ((uint64_t)b[6] << 48) | ((uint64_t)b[7] << 56);
    return 0;
}

static int rng_below(struct rng *r, uint64_t bound, uint64_t *out)
{
    uint64_t v;
    if (bound <= 1) { *out = 0; return 0; }
    if (rng_read(r, &v) != 0) return -1;
    *out = v % bound;
    return 0;
}

static void rng_close(struct rng *r)
{
    if (r->fp && r->own) fclose(r->fp);
    r->fp = NULL;
}

static int write_line(FILE *out, const char *s, size_t len, int delim)
{
    if (len > 0 && fwrite(s, 1, len, out) != len) return -1;
    if (fputc(delim, out) == EOF) return -1;
    return 0;
}

int main(int argc, char **argv)
{
    int opt;
    int opt_e = 0, opt_r = 0, opt_n = 0, opt_o = 0, opt_i = 0;
    const char *range_arg = NULL, *count_arg = NULL, *out_arg = NULL;
    const char *rand_arg = NULL;
    const char *file = NULL;
    uint64_t count = 0;
    uint64_t lo = 0, hi = 0;
    struct lines lines = { NULL, NULL, 0, 0 };
    struct rng rng = { NULL, NULL, 0 };
    FILE *in = stdin;
    FILE *out = stdout;
    int delim = '\n';
    int status = 0;
    int streaming = 0;
    size_t i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "ei:n:o:rR:z")) != -1) {
        switch (opt) {
        case 'e': opt_e = 1; break;
        case 'i': opt_i = 1; range_arg = optarg; break;
        case 'n': opt_n = 1; count_arg = optarg; break;
        case 'o': opt_o = 1; out_arg = optarg; break;
        case 'r': opt_r = 1; break;
        case 'R': rand_arg = optarg; break;
        case 'z': delim = '\0'; break;
        default: return 1;
        }
    }
    if (opt_e && opt_i) {
        cu_error(0, 0, "cannot combine -e and -i options");
        return 1;
    }
    if (opt_n && parse_u64(count_arg, &count) != 0) {
        cu_error(0, 0, "invalid line count: '%s'", count_arg);
        return 1;
    }
    if (opt_i) {
        const char *dash;
        if (optind != argc) {
            cu_error(0, 0, "extra operand '%s'", argv[optind]);
            return 1;
        }
        dash = strchr(range_arg, '-');
        if (!dash || dash == range_arg || dash[1] == '\0' ||
            strchr(dash + 1, '-') != NULL) {
            cu_error(0, 0, "invalid input range: '%s'", range_arg);
            return 1;
        }
        {
            char *a = cu_xstrndup(range_arg, (size_t)(dash - range_arg));
            int rc1 = parse_u64(a, &lo);
            int rc2 = parse_u64(dash + 1, &hi);
            free(a);
            if (rc1 != 0 || rc2 != 0 || lo > hi) {
                cu_error(0, 0, "invalid input range: '%s'", range_arg);
                return 1;
            }
        }
        if (hi - lo > (uint64_t)SIZE_MAX - 1) {
            cu_error(0, 0, "input range too large: '%s'", range_arg);
            return 1;
        }
        {
            uint64_t v;
            for (v = lo; ; v++) {
                char num[32];
                int n = snprintf(num, sizeof num, "%llu", (unsigned long long)v);
                add_line(&lines, num, (size_t)n);
                if (v == hi) break;
            }
        }
    } else if (opt_e) {
        for (i = (size_t)optind; i < (size_t)argc; i++)
            add_line(&lines, argv[i], strlen(argv[i]));
    } else {
        if (optind + 1 < argc) {
            cu_error(0, 0, "extra operand '%s'", argv[optind + 1]);
            return 1;
        }
        if (optind < argc) {
            file = argv[optind];
            if (strcmp(file, "-") != 0) {
                in = fopen(file, "rb");
                if (!in) {
                    cu_error(1, errno, "%s", file);
                    return 1;
                }
            }
        }
        {
            struct stat st;
            if (fstat(fileno(in), &st) == 0 && !S_ISREG(st.st_mode))
                streaming = 1;
        }
        if (read_lines(in, delim, &lines) != 0) {
            cu_error(1, errno, "read error");
            if (in != stdin) fclose(in);
            free_lines(&lines);
            return 1;
        }
        if (in != stdin) fclose(in);
    }
    if (opt_o) {
        out = fopen(out_arg, "wb");
        if (!out) {
            cu_error(1, errno, "%s", out_arg);
            free_lines(&lines);
            return 1;
        }
    }
    if (lines.n > 0) {
        if (rng_open(&rng, rand_arg) != 0) {
            cu_error(1, errno, "%s", rng.path);
            status = 1;
        } else if (opt_r) {
            uint64_t emitted = 0;
            if (opt_n && count == 0) {
                /* no output */
            } else {
                for (;;) {
                    uint64_t pick;
                    if (rng_below(&rng, (uint64_t)lines.n, &pick) != 0) {
                        cu_error(0, errno, "random source read error");
                        status = 1;
                        break;
                    }
                    if (write_line(out, lines.v[pick], lines.len[pick], delim) != 0) {
                        cu_error(0, errno, "write error");
                        status = 1;
                        break;
                    }
                    emitted++;
                    if (opt_n && emitted >= count) break;
                }
            }
        } else {
            struct lines work;
            struct lines *lp = &lines;
            size_t limit;
            if (streaming && opt_n && count < (uint64_t)lines.n) {
                uint64_t k = count;
                uint64_t idx;
                memset(&work, 0, sizeof work);
                for (idx = 0; idx < k; idx++)
                    add_line(&work, lines.v[idx], lines.len[idx]);
                for (idx = k; idx < (uint64_t)lines.n; idx++) {
                    uint64_t j;
                    if (rng_below(&rng, idx + 1, &j) != 0) {
                        cu_error(0, errno, "random source read error");
                        status = 1;
                        break;
                    }
                    if (j < k) {
                        free(work.v[j]);
                        work.v[j] = cu_xmalloc(lines.len[idx] + 1);
                        memcpy(work.v[j], lines.v[idx], lines.len[idx]);
                        work.v[j][lines.len[idx]] = '\0';
                        work.len[j] = lines.len[idx];
                    }
                }
                if (status == 0) lp = &work;
            }
            if (status == 0) {
                limit = lp->n;
                if (opt_n && count < (uint64_t)limit) limit = (size_t)count;
                for (i = 0; i < limit; i++) {
                    uint64_t pick;
                    size_t j;
                    if (rng_below(&rng, (uint64_t)(lp->n - i), &pick) != 0) {
                        cu_error(0, errno, "random source read error");
                        status = 1;
                        break;
                    }
                    j = i + (size_t)pick;
                    if (write_line(out, lp->v[j], lp->len[j], delim) != 0) {
                        cu_error(0, errno, "write error");
                        status = 1;
                        break;
                    }
                    if (j != i) {
                        char *ts = lp->v[i]; lp->v[i] = lp->v[j]; lp->v[j] = ts;
                        size_t tl = lp->len[i]; lp->len[i] = lp->len[j]; lp->len[j] = tl;
                    }
                }
            }
            if (lp == &work) free_lines(&work);
        }
        rng_close(&rng);
    }
    if (out != stdout) {
        if (fclose(out) != 0) {
            cu_error(0, errno, "write error");
            status = 1;
        }
    } else if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    free_lines(&lines);
    return status;
}
