#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct row {
    char **fields;
    size_t n, cap;
};

static void add_field(struct row *r, const char *s, size_t len)
{
    if (r->n == r->cap) {
        r->cap = r->cap ? r->cap * 2 : 8;
        r->fields = cu_xrealloc(r->fields, r->cap * sizeof *r->fields);
    }
    r->fields[r->n++] = cu_xstrndup(s, len);
}

static void split_row(struct row *r, const char *line, size_t len, const char *sep)
{
    if (!sep) {
        size_t i = 0;
        while (i < len) {
            size_t st;
            while (i < len && (line[i] == ' ' || line[i] == '\t')) i++;
            if (i >= len) break;
            st = i;
            while (i < len && line[i] != ' ' && line[i] != '\t') i++;
            add_field(r, line + st, i - st);
        }
    } else {
        size_t i = 0, st = 0;
        while (i <= len) {
            if (i == len || strchr(sep, line[i])) {
                add_field(r, line + st, i - st);
                st = i + 1;
            }
            i++;
        }
    }
}

int main(int argc, char **argv)
{
    int opt, table = 0, fillrows = 0, keep_empty = 0;
    const char *sep = NULL, *outsep = "  ";
    int width = 0, status = 0, i;
    struct row *rows = NULL;
    size_t nrows = 0, caprows = 0;
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    FILE *fp = stdin;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "ts:o:c:xL")) != -1) {
        switch (opt) {
        case 't': table = 1; break;
        case 's': sep = optarg; break;
        case 'o': outsep = optarg; break;
        case 'c': width = atoi(optarg); break;
        case 'x': fillrows = 1; break;
        case 'L': keep_empty = 1; break;
        default: return 2;
        }
    }
    if (optind < argc) {
        fp = fopen(argv[optind], "r");
        if (!fp) { cu_error(1, errno, "%s", argv[optind]); return 1; }
    }
    while ((n = getline(&line, &cap, fp)) >= 0) {
        struct row r;
        if (n > 0 && line[n - 1] == '\n') line[--n] = '\0';
        if (n == 0 && !keep_empty) continue;
        memset(&r, 0, sizeof r);
        if (table) split_row(&r, line, (size_t)n, sep);
        else add_field(&r, line, (size_t)n);
        if (nrows == caprows) {
            caprows = caprows ? caprows * 2 : 32;
            rows = cu_xrealloc(rows, caprows * sizeof *rows);
        }
        rows[nrows++] = r;
    }
    if (ferror(fp)) { cu_error(0, errno, "read error"); status = 1; }
    if (fp != stdin) fclose(fp);
    free(line);
    if (table) {
        size_t maxc = 0, c, r;
        size_t *wid;
        for (r = 0; r < nrows; r++) if (rows[r].n > maxc) maxc = rows[r].n;
        wid = cu_xcalloc(maxc ? maxc : 1, sizeof *wid);
        for (r = 0; r < nrows; r++)
            for (c = 0; c < rows[r].n; c++) {
                size_t w = strlen(rows[r].fields[c]);
                if (w > wid[c]) wid[c] = w;
            }
        for (r = 0; r < nrows; r++) {
            if (rows[r].n == 0 && keep_empty) {
                size_t k2;
                for (k2 = 0; k2 + 1 < maxc; k2++) {
                    size_t pad = wid[k2];
                    while (pad-- > 0) putchar(' ');
                    fputs(outsep, stdout);
                }
                putchar('\n');
                continue;
            }
            for (c = 0; c < rows[r].n; c++) {
                fputs(rows[r].fields[c], stdout);
                if (c + 1 < rows[r].n) {
                    size_t pad = wid[c] - strlen(rows[r].fields[c]);
                    while (pad-- > 0) putchar(' ');
                    fputs(outsep, stdout);
                }
            }
            putchar('\n');
        }
        free(wid);
    } else if (nrows > 0) {
        size_t maxw = 0, r, c = 1, rows_per_col, started = 0;
        size_t colwidth;
        int termw = width > 0 ? width : 80;
        const char *cols = getenv("COLUMNS");
        if (!width && cols && atoi(cols) > 0) termw = atoi(cols);
        for (r = 0; r < nrows; r++) {
            size_t w = strlen(rows[r].fields[0]);
            if (w > maxw) maxw = w;
        }
        colwidth = (maxw / 8 + 1) * 8;
        if (colwidth < 8) colwidth = 8;
        c = (size_t)termw / colwidth;
        if (c < 1) c = 1;
        if (c > nrows) c = nrows;
        rows_per_col = (nrows + c - 1) / c;
        for (r = 0; r < rows_per_col; r++) {
            size_t col, outcol = 0;
            for (col = 0; col < c; col++) {
                size_t idx = fillrows ? r * c + col : col * rows_per_col + r;
                if (idx >= nrows) continue;
                if (started) {
                    size_t target = col * colwidth;
                    while (outcol < target) {
                        size_t next = (outcol / 8 + 1) * 8;
                        if (next <= target) { putchar('\t'); outcol = next; }
                        else { putchar(' '); outcol++; }
                    }
                }
                fputs(rows[idx].fields[0], stdout);
                outcol += strlen(rows[idx].fields[0]);
                started = 1;
            }
            if (started) putchar('\n');
            started = 0;
        }
    }
    for (i = 0; i < (int)nrows; i++) {
        size_t k;
        for (k = 0; k < rows[i].n; k++) free(rows[i].fields[k]);
        free(rows[i].fields);
    }
    free(rows);
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
