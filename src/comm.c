#include "cu.h"

#include <errno.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int zero_terminated;

struct reader {
    FILE *fp;
    char *line;
    size_t cap;
    ssize_t len;
    int eof;
    int ok;
};

static void rd_next(struct reader *r, const char *name)
{
    if (r->eof) return;
    r->len = getdelim(&r->line, &r->cap, zero_terminated ? '\0' : '\n', r->fp);
    if (r->len < 0) {
        if (ferror(r->fp)) {
            cu_error(0, errno, "%s: read error", name);
            r->ok = 0;
        }
        r->eof = 1;
    }
}

static int cmp_lines(const struct reader *a, const struct reader *b)
{
    char *la = cu_xstrndup(a->line, (size_t)a->len);
    char *lb = cu_xstrndup(b->line, (size_t)b->len);
    int r = strcoll(la, lb);
    free(la);
    free(lb);
    return r;
}

static void emit_col(int col, int s1, int s2, int s3, const char *line, size_t len)
{
    int tabs = 0;
    if (col == 2 && !s1) tabs++;
    if (col == 3) {
        if (!s1) tabs++;
        if (!s2) tabs++;
    }
    (void)s3;
    while (tabs-- > 0) putchar('\t');
    fwrite(line, 1, len, stdout);
    if (len == 0 || line[len - 1] != (zero_terminated ? '\0' : '\n'))
        putchar(zero_terminated ? '\0' : '\n');
}

int main(int argc, char **argv)
{
    int opt, s1 = 0, s2 = 0, s3 = 0, status = 0;
    struct reader a, b;
    const char *na, *nb;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    while ((opt = getopt(argc, argv, "123z")) != -1) {
        switch (opt) {
        case '1': s1 = 1; break;
        case '2': s2 = 1; break;
        case '3': s3 = 1; break;
        case 'z': zero_terminated = 1; break;
        default: return 2;
        }
    }
    if (argc - optind != 2) {
        cu_error(2, 0, "usage: comm [-123] file1 file2");
        return 2;
    }
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    na = argv[optind];
    nb = argv[optind + 1];
    a.fp = strcmp(na, "-") == 0 ? stdin : fopen(na, "r");
    b.fp = strcmp(nb, "-") == 0 ? stdin : fopen(nb, "r");
    if (!a.fp) { cu_error(0, errno, "%s", na); return 1; }
    if (!b.fp) { cu_error(0, errno, "%s", nb); if (a.fp != stdin) fclose(a.fp); return 1; }
    a.ok = b.ok = 1;
    rd_next(&a, na);
    rd_next(&b, nb);
    while (!a.eof || !b.eof) {
        int c;
        if (a.eof) c = 1;
        else if (b.eof) c = -1;
        else c = cmp_lines(&a, &b);
        if (c < 0) {
            if (!s1) emit_col(1, s1, s2, s3, a.line, (size_t)a.len);
            rd_next(&a, na);
        } else if (c > 0) {
            if (!s2) emit_col(2, s1, s2, s3, b.line, (size_t)b.len);
            rd_next(&b, nb);
        } else {
            if (!s3) emit_col(3, s1, s2, s3, a.line, (size_t)a.len);
            rd_next(&a, na);
            rd_next(&b, nb);
        }
    }
    if (!a.ok || !b.ok) status = 1;
    if (a.fp != stdin) fclose(a.fp);
    if (b.fp != stdin) fclose(b.fp);
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    free(a.line);
    free(b.line);
    return status;
}
