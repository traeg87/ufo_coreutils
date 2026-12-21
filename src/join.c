#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct line {
    char *buf;
    char **f;
    int nf;
};

struct outspec {
    int src;          /* 0 = join field, 1 = file1, 2 = file2 */
    long long field;
};

static int delim = -1; /* -1 = whitespace, else char */
static long long jf1 = 1, jf2 = 1;
static int a1, a2, v1, v2;
static const char *empty_str = "";
static struct outspec *outs;
static size_t nouts, cap_outs;
static int have_out;

static void split_line(struct line *ln, char *buf)
{
    int cap = 8;
    ln->buf = buf;
    ln->f = cu_xmalloc((size_t)cap * sizeof *ln->f);
    ln->nf = 0;
    if (delim >= 0) {
        char *p = buf;
        ln->f[ln->nf++] = p;
        for (;;) {
            char *q = strchr(p, delim);
            if (!q) break;
            *q = '\0';
            p = q + 1;
            if (ln->nf == cap) { cap *= 2; ln->f = cu_xrealloc(ln->f, (size_t)cap * sizeof *ln->f); }
            ln->f[ln->nf++] = p;
        }
    } else {
        char *p = buf;
        for (;;) {
            while (*p == ' ' || *p == '\t') p++;
            if (!*p) break;
            if (ln->nf == cap) { cap *= 2; ln->f = cu_xrealloc(ln->f, (size_t)cap * sizeof *ln->f); }
            ln->f[ln->nf++] = p;
            while (*p && *p != ' ' && *p != '\t') p++;
            if (!*p) break;
            *p++ = '\0';
        }
    }
}

static const char *get_field(const struct line *ln, long long idx)
{
    if (idx >= 1 && idx <= ln->nf) return ln->f[idx - 1];
    return NULL;
}

static int read_all(const char *path, struct line **out, size_t *n)
{
    FILE *fp;
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    size_t cnt = 0, arrcap = 0;
    struct line *arr = NULL;
    int is_stdin = (strcmp(path, "-") == 0);

    if (is_stdin) fp = stdin;
    else {
        fp = fopen(path, "r");
        if (!fp) { cu_error(0, errno, "%s", path); return -1; }
    }
    while ((len = getline(&line, &cap, fp)) >= 0) {
        char *copy;
        if (len > 0 && line[len - 1] == '\n') len--;
        copy = cu_xstrndup(line, (size_t)len);
        if (cnt == arrcap) {
            arrcap = arrcap ? arrcap * 2 : 256;
            arr = cu_xrealloc(arr, arrcap * sizeof *arr);
        }
        split_line(&arr[cnt], copy);
        cnt++;
    }
    if (ferror(fp)) {
        cu_error(0, errno, "%s: read error", is_stdin ? "standard input" : path);
        free(line);
        if (!is_stdin) fclose(fp);
        return -1;
    }
    free(line);
    if (!is_stdin) fclose(fp);
    *out = arr;
    *n = cnt;
    return 0;
}

static void add_out(int src, long long field)
{
    if (nouts == cap_outs) {
        cap_outs = cap_outs ? cap_outs * 2 : 8;
        outs = cu_xrealloc(outs, cap_outs * sizeof *outs);
    }
    outs[nouts].src = src;
    outs[nouts].field = field;
    nouts++;
}

static int parse_outspec(const char *s)
{
    const char *p = s;
    while (*p) {
        const char *start;
        size_t tl = 0;
        while (*p == ',' || *p == ' ' || *p == '\t') p++;
        if (!*p) break;
        start = p;
        while (*p && *p != ',' && *p != ' ' && *p != '\t') p++;
        tl = (size_t)(p - start);
        if (tl == 1 && start[0] == '0') {
            add_out(0, 0);
        } else if (tl >= 3 && (start[0] == '1' || start[0] == '2') && start[1] == '.') {
            size_t k = 2;
            long long f = 0;
            if (start[k] < '0' || start[k] > '9') return -1;
            while (k < tl && start[k] >= '0' && start[k] <= '9') {
                int d = start[k] - '0';
                if (f > (LLONG_MAX - d) / 10) return -1;
                f = f * 10 + d;
                k++;
            }
            if (k != tl || f < 1) return -1;
            add_out(start[0] - '0', f);
        } else return -1;
    }
    return 0;
}

static char outdelim(void) { return delim >= 0 ? (char)delim : ' '; }

static void emit_joined(const struct line *l1, const struct line *l2)
{
    if (have_out) {
        size_t i;
        for (i = 0; i < nouts; i++) {
            const char *v = NULL;
            if (outs[i].src == 0) v = get_field(l1, jf1);
            else if (outs[i].src == 1) v = get_field(l1, outs[i].field);
            else v = get_field(l2, outs[i].field);
            if (i > 0) putchar(outdelim());
            fputs(v ? v : empty_str, stdout);
        }
    } else {
        long long f;
        fputs(get_field(l1, jf1) ? get_field(l1, jf1) : empty_str, stdout);
        for (f = jf1 + 1; jf1 < l1->nf && f <= l1->nf; f++) { putchar(outdelim()); fputs(l1->f[f - 1], stdout); }
        for (f = jf2 + 1; jf2 < l2->nf && f <= l2->nf; f++) { putchar(outdelim()); fputs(l2->f[f - 1], stdout); }
    }
    putchar('\n');
}

static void emit_unpaired(const struct line *l, int which)
{
    long long jf = which == 1 ? jf1 : jf2;
    if (have_out) {
        size_t i;
        for (i = 0; i < nouts; i++) {
            const char *v = NULL;
            if (outs[i].src == 0) v = get_field(l, jf);
            else if (outs[i].src == which) v = get_field(l, outs[i].field);
            if (i > 0) putchar(outdelim());
            fputs(v ? v : empty_str, stdout);
        }
    } else {
        long long f;
        const char *jv = get_field(l, jf);
        fputs(jv ? jv : empty_str, stdout);
        for (f = 1; f <= l->nf; f++) {
            if (f == jf) continue;
            putchar(outdelim());
            fputs(l->f[f - 1], stdout);
        }
    }
    putchar('\n');
}

static const char *jfield(const struct line *l, long long jf)
{
    const char *v = get_field(l, jf);
    return v ? v : "";
}

int main(int argc, char **argv)
{
    int opt, status = 0;
    struct line *l1 = NULL, *l2 = NULL;
    size_t n1 = 0, n2 = 0;
    size_t i, j;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    while ((opt = getopt(argc, argv, "a:e:o:t:v:1:2:")) != -1) {
        switch (opt) {
        case 'a': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || (v != 1 && v != 2)) { cu_error(2, 0, "invalid file number '%s'", optarg); return 2; }
            if (v == 1) a1 = 1; else a2 = 1;
            break;
        }
        case 'e': empty_str = optarg; break;
        case 'o':
            have_out = 1;
            if (parse_outspec(optarg) != 0) { cu_error(2, 0, "invalid field list '%s'", optarg); return 2; }
            break;
        case 't':
            if (strlen(optarg) != 1) { cu_error(2, 0, "delimiter must be a single character"); return 2; }
            delim = (unsigned char)optarg[0];
            break;
        case 'v': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || (v != 1 && v != 2)) { cu_error(2, 0, "invalid file number '%s'", optarg); return 2; }
            if (v == 1) v1 = 1; else v2 = 1;
            break;
        }
        case '1':
            if (cu_parse_ll(optarg, &jf1) != 0 || jf1 < 1) { cu_error(2, 0, "invalid field '%s'", optarg); return 2; }
            break;
        case '2':
            if (cu_parse_ll(optarg, &jf2) != 0 || jf2 < 1) { cu_error(2, 0, "invalid field '%s'", optarg); return 2; }
            break;
        default: return 2;
        }
    }
    if (argc - optind != 2) {
        cu_error(2, 0, "usage: join [-a n|-v n] [-e string] [-o list] [-t char] [-1 field] [-2 field] file1 file2");
        return 2;
    }
    if (read_all(argv[optind], &l1, &n1) != 0) return 1;
    if (read_all(argv[optind + 1], &l2, &n2) != 0) {
        size_t k;
        for (k = 0; k < n1; k++) { free(l1[k].f); free(l1[k].buf); }
        free(l1);
        free(outs);
        return 1;
    }

    i = 0;
    j = 0;
    while (i < n1 || j < n2) {
        int c;
        if (i >= n1) c = 1;
        else if (j >= n2) c = -1;
        else {
            int r = strcoll(jfield(&l1[i], jf1), jfield(&l2[j], jf2));
            c = (r > 0) - (r < 0);
        }
        if (c < 0) {
            if (a1 || v1) emit_unpaired(&l1[i], 1);
            i++;
        } else if (c > 0) {
            if (a2 || v2) emit_unpaired(&l2[j], 2);
            j++;
        } else {
            size_t i2 = i, j2 = j;
            const char *key2 = jfield(&l2[j], jf2);
            const char *key1 = jfield(&l1[i], jf1);
            while (i2 < n1 && strcoll(jfield(&l1[i2], jf1), key2) == 0) i2++;
            while (j2 < n2 && strcoll(key1, jfield(&l2[j2], jf2)) == 0) j2++;
            if (!(v1 || v2)) {
                size_t a, b;
                for (a = i; a < i2; a++)
                    for (b = j; b < j2; b++)
                        emit_joined(&l1[a], &l2[b]);
            }
            i = i2;
            j = j2;
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    (void)nouts;
    {
        size_t k;
        for (k = 0; k < n1; k++) { free(l1[k].f); free(l1[k].buf); }
        for (k = 0; k < n2; k++) { free(l2[k].f); free(l2[k].buf); }
        free(l1);
        free(l2);
    }
    free(outs);
    return status;
}
