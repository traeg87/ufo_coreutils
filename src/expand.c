#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct tabs {
    long long *v;
    size_t n;
    int single;
};

static int parse_tablist(const char *s, struct tabs *t)
{
    size_t cap = 0;
    char *copy = cu_xstrdup(s);
    char *p = copy;
    t->v = NULL;
    t->n = 0;
    t->single = 0;
    while (*p) {
        char *end;
        long long v;
        while (*p == ',' || *p == ' ' || *p == '\t') p++;
        if (!*p) break;
        if (*p < '0' || *p > '9') { free(copy); free(t->v); t->v = NULL; return -1; }
        errno = 0;
        v = strtoll(p, &end, 10);
        if (errno || end == p || v <= 0) { free(copy); free(t->v); t->v = NULL; return -1; }
        if (t->n > 0 && v <= t->v[t->n - 1]) { free(copy); free(t->v); t->v = NULL; return -1; }
        if (t->n == cap) {
            cap = cap ? cap * 2 : 8;
            t->v = cu_xrealloc(t->v, cap * sizeof *t->v);
        }
        t->v[t->n++] = v;
        p = end;
        if (*p && *p != ',' && *p != ' ' && *p != '\t') { free(copy); free(t->v); t->v = NULL; return -1; }
    }
    free(copy);
    if (t->n == 0) { free(t->v); t->v = NULL; return -1; }
    t->single = (t->n == 1);
    return 0;
}

static long long next_stop(const struct tabs *t, long long col)
{
    size_t i;
    if (t->single) {
        long long n = t->v[0];
        return (col / n + 1) * n;
    }
    for (i = 0; i < t->n; i++)
        if (t->v[i] > col) return t->v[i];
    return -1;
}

static int expand_stream(FILE *fp, const char *name, const struct tabs *tabs, int initial)
{
    int c;
    long long col = 0;
    int leading = 1;

    while ((c = getc(fp)) != EOF) {
        if (c == '\t') {
            if (initial && !leading) {
                putchar(c);
                col++;
                continue;
            }
            {
                long long stop = next_stop(tabs, col);
                if (stop < 0) stop = col + 1;
                while (col < stop) {
                    putchar(' ');
                    col++;
                }
            }
        } else if (c == '\b') {
            putchar(c);
            if (col > 0) col--;
        } else if (c == '\n') {
            putchar(c);
            col = 0;
            leading = 1;
        } else {
            putchar(c);
            col++;
            if (c != ' ') leading = 0;
        }
    }
    if (ferror(fp)) {
        cu_error(0, errno, "%s: read error", name);
        return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    struct tabs tabs;
    const char *tablist = "8";
    int initial = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "it:")) != -1) {
        switch (opt) {
        case 'i': initial = 1; break;
        case 't': tablist = optarg; break;
        default: return 2;
        }
    }
    if (parse_tablist(tablist, &tabs) != 0) {
        cu_error(2, 0, "invalid tab list '%s'", tablist);
        return 2;
    }
    if (optind == argc) {
        if (expand_stream(stdin, "standard input", &tabs, initial) != 0) status = 1;
    } else {
        for (i = optind; i < argc; i++) {
            FILE *fp;
            if (strcmp(argv[i], "-") == 0) fp = stdin;
            else {
                fp = fopen(argv[i], "r");
                if (!fp) { cu_error(0, errno, "%s", argv[i]); status = 1; continue; }
            }
            if (expand_stream(fp, argv[i], &tabs, initial) != 0) status = 1;
            if (fp != stdin) fclose(fp);
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    free(tabs.v);
    return status;
}
