#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct range {
    long long lo, hi;
};

struct rlist {
    struct range *v;
    size_t n, cap;
};

static void add_range(struct rlist *l, long long lo, long long hi)
{
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 8;
        l->v = cu_xrealloc(l->v, l->cap * sizeof *l->v);
    }
    l->v[l->n].lo = lo;
    l->v[l->n].hi = hi;
    l->n++;
}

static int range_cmp(const void *a, const void *b)
{
    const struct range *x = a, *y = b;
    if (x->lo != y->lo) return x->lo < y->lo ? -1 : 1;
    if (x->hi != y->hi) return x->hi < y->hi ? -1 : 1;
    return 0;
}

static int parse_list(const char *s, struct rlist *l)
{
    const char *p = s;
    if (!*p) return -1;
    for (;;) {
        long long lo = 0, hi = 0;
        int has_lo = 0, has_hi = 0;
        if (*p == '-') {
            p++;
            if (*p < '0' || *p > '9') return -1;
            while (*p >= '0' && *p <= '9') { hi = hi * 10 + (*p - '0'); p++; if (hi > LLONG_MAX / 10) return -1; }
            has_hi = 1;
            lo = 1;
        } else {
            if (*p < '0' || *p > '9') return -1;
            while (*p >= '0' && *p <= '9') { lo = lo * 10 + (*p - '0'); p++; if (lo > LLONG_MAX / 10) return -1; }
            has_lo = 1;
            hi = lo;
            if (*p == '-') {
                p++;
                if (*p >= '0' && *p <= '9') {
                    hi = 0;
                    while (*p >= '0' && *p <= '9') { hi = hi * 10 + (*p - '0'); p++; if (hi > LLONG_MAX / 10) return -1; }
                    has_hi = 1;
                } else {
                    hi = LLONG_MAX;
                }
            }
        }
        (void)has_lo; (void)has_hi;
        if (lo < 1 || hi < lo) return -1;
        add_range(l, lo, hi);
        if (*p == ',') {
            p++;
            if (!*p) return -1;
            continue;
        }
        if (*p != '\0') return -1;
        break;
    }
    qsort(l->v, l->n, sizeof *l->v, range_cmp);
    /* Merge overlapping or adjacent ranges. */
    {
        size_t i, w = 0;
        for (i = 0; i < l->n; i++) {
            if (w > 0 && l->v[i].lo <= l->v[w - 1].hi +
                    (l->v[w - 1].hi == LLONG_MAX ? 0 : 1)) {
                if (l->v[i].hi > l->v[w - 1].hi) l->v[w - 1].hi = l->v[i].hi;
            } else {
                l->v[w++] = l->v[i];
            }
        }
        l->n = w;
    }
    return 0;
}

static int selected(const struct rlist *l, long long pos)
{
    size_t i;
    for (i = 0; i < l->n; i++) {
        if (pos < l->v[i].lo) return 0;
        if (pos <= l->v[i].hi) return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, mode = 0, status = 0, i;
    struct rlist list = { NULL, 0, 0 };
    const char *listspec = NULL;
    char delim = '\t';
    int suppress = 0, have_d = 0;
    const char *files_start;
    int nfiles;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "b:c:d:f:ns")) != -1) {
        switch (opt) {
        case 'b': mode = 'b'; listspec = optarg; break;
        case 'c': mode = 'c'; listspec = optarg; break;
        case 'f': mode = 'f'; listspec = optarg; break;
        case 'd':
            if (strlen(optarg) != 1) {
                cu_error(2, 0, "delimiter must be a single character");
                return 2;
            }
            delim = optarg[0];
            have_d = 1;
            break;
        case 'n': break;
        case 's': suppress = 1; break;
        default: return 2;
        }
    }
    if (!mode) {
        cu_error(2, 0, "usage: cut -b list [-n] | -c list | -f list [-s] [-d delim] [file...]");
        return 2;
    }
    if (have_d && mode != 'f') {
        cu_error(2, 0, "-d is only valid with -f");
        return 2;
    }
    if (parse_list(listspec, &list) != 0) {
        cu_error(2, 0, "invalid list '%s'", listspec);
        return 2;
    }
    files_start = argv[optind];
    nfiles = argc - optind;

    for (i = 0; i < (nfiles > 0 ? nfiles : 1); i++) {
        const char *path = nfiles > 0 ? argv[optind + i] : NULL;
        FILE *fp;
        char *line = NULL;
        size_t cap = 0;
        ssize_t len;

        if (!path || strcmp(path, "-") == 0) fp = stdin;
        else {
            fp = fopen(path, "r");
            if (!fp) { cu_error(0, errno, "%s", path); status = 1; continue; }
        }
        while ((len = getline(&line, &cap, fp)) >= 0) {
            size_t body = (size_t)len;
            if (body > 0 && line[body - 1] == '\n') body--;
            if (mode == 'b' || mode == 'c') {
                size_t k;
                for (k = 0; k < body; k++)
                    if (selected(&list, (long long)k + 1)) putchar(line[k]);
                putchar('\n');
            } else {
                char *p = line;
                size_t end = body;
                char *dpos = memchr(line, delim, end);
                if (!dpos) {
                    if (!suppress) fwrite(line, 1, body, stdout);
                    if (!suppress) putchar('\n');
                    continue;
                }
                {
                    long long field = 1;
                    int first = 1;
                    size_t start = 0;
                    size_t k;
                    for (k = 0; k <= end; k++) {
                        if (k == end || line[k] == delim) {
                            if (selected(&list, field)) {
                                if (!first) putchar(delim);
                                fwrite(line + start, 1, k - start, stdout);
                                first = 0;
                            }
                            start = k + 1;
                            field++;
                        }
                    }
                    putchar('\n');
                }
                (void)p;
            }
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", path ? path : "standard input"); status = 1; }
        if (fp != stdin) fclose(fp);
        free(line);
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    free(list.v);
    (void)files_start;
    return status;
}
