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
    t->v = NULL; t->n = 0; t->single = 0;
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
        if (t->n == cap) { cap = cap ? cap * 2 : 8; t->v = cu_xrealloc(t->v, cap * sizeof *t->v); }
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

static int unexpand_stream(FILE *fp, const char *name, const struct tabs *tabs, int all)
{
    int c;
    long long col = 0;
    int leading = 1;
    int status = 0;

    while ((c = getc(fp)) != EOF) {
        if (c == ' ' || c == '\t') {
            int convert = all || leading;
            if (!convert) {
                putchar(c);
                if (c == '\t') {
                    long long stop = next_stop(tabs, col);
                    col = stop >= 0 ? stop : col + 1;
                } else {
                    col++;
                }
                continue;
            }
            /* Gather the whole blank run and its end column. */
            {
                long long pos = col, end_col;
                if (c == '\t') {
                    long long stop = next_stop(tabs, pos);
                    end_col = stop >= 0 ? stop : pos + 1;
                } else {
                    end_col = pos + 1;
                }
                for (;;) {
                    int d = getc(fp);
                    if (d == ' ') { end_col++; }
                    else if (d == '\t') {
                        long long stop = next_stop(tabs, end_col);
                        end_col = stop >= 0 ? stop : end_col + 1;
                    } else {
                        if (d != EOF) ungetc(d, fp);
                        break;
                    }
                }
                /* Emit tabs where a tab stop is reached exactly within the run. */
                while (pos < end_col) {
                    long long stop = next_stop(tabs, pos);
                    if (stop > pos && stop <= end_col) {
                        putchar('\t');
                        pos = stop;
                    } else {
                        putchar(' ');
                        pos++;
                    }
                }
                col = end_col;
            }
            continue;
        }
        if (c == '\n') {
            putchar(c);
            col = 0;
            leading = 1;
        } else if (c == '\b') {
            putchar(c);
            if (col > 0) col--;
            if (all) leading = 1;
        } else if (c == '\r') {
            putchar(c);
            col = 0;
        } else {
            putchar(c);
            col++;
            leading = 0;
        }
    }
    if (ferror(fp)) {
        cu_error(0, errno, "%s: read error", name);
        status = 1;
    }
    return status;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i, all = 0;
    struct tabs tabs;
    const char *tablist = "8";

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "at:")) != -1) {
        switch (opt) {
        case 'a': all = 1; break;
        case 't': all = 1; tablist = optarg; break;
        default: return 2;
        }
    }
    if (parse_tablist(tablist, &tabs) != 0) {
        cu_error(2, 0, "invalid tab list '%s'", tablist);
        return 2;
    }
    if (optind == argc) {
        if (unexpand_stream(stdin, "standard input", &tabs, all) != 0) status = 1;
    } else {
        for (i = optind; i < argc; i++) {
            FILE *fp;
            if (strcmp(argv[i], "-") == 0) fp = stdin;
            else {
                fp = fopen(argv[i], "r");
                if (!fp) { cu_error(0, errno, "%s", argv[i]); status = 1; continue; }
            }
            if (unexpand_stream(fp, argv[i], &tabs, all) != 0) status = 1;
            if (fp != stdin) fclose(fp);
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    free(tabs.v);
    return status;
}
