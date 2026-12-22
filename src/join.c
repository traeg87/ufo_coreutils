#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

struct line {
    char *buf;
    char **f;
    int nf;
};

struct src {
    FILE *fp;
    const char *name;
    int is_stdin;
    char *readbuf;
    size_t cap;
    int eof;
    int err;
    struct line cur;
    int have;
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
static int ignore_case, zero_term;

static int key_cmp(const char *a, const char *b)
{
    if (ignore_case) return strcasecmp(a, b);
    return strcoll(a, b);
}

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

static void free_line(struct line *ln)
{
    free(ln->f);
    free(ln->buf);
    ln->f = NULL;
    ln->buf = NULL;
    ln->nf = 0;
}

static const char *get_field(const struct line *ln, long long idx)
{
    if (idx >= 1 && idx <= ln->nf) return ln->f[idx - 1];
    return NULL;
}

static int src_next(struct src *s)
{
    ssize_t len;
    char *copy;
    free_line(&s->cur);
    s->have = 0;
    if (s->eof) return 0;
    len = getdelim(&s->readbuf, &s->cap, zero_term ? '\0' : '\n', s->fp);
    if (len < 0) {
        if (ferror(s->fp)) {
            cu_error(0, errno, "%s: read error",
                     s->is_stdin ? "standard input" : s->name);
            s->err = 1;
        }
        s->eof = 1;
        return 0;
    }
    if (len > 0 && s->readbuf[len - 1] == (zero_term ? '\0' : '\n')) len--;
    copy = cu_xstrndup(s->readbuf, (size_t)len);
    split_line(&s->cur, copy);
    s->have = 1;
    return 1;
}

static int src_open(struct src *s, const char *path)
{
    memset(s, 0, sizeof *s);
    s->name = path;
    s->is_stdin = (strcmp(path, "-") == 0);
    if (s->is_stdin) s->fp = stdin;
    else {
        s->fp = fopen(path, "r");
        if (!s->fp) { cu_error(0, errno, "%s", path); s->err = 1; return -1; }
    }
    src_next(s);
    return s->err ? -1 : 0;
}

static void src_close(struct src *s)
{
    free_line(&s->cur);
    free(s->readbuf);
    if (s->fp && !s->is_stdin) fclose(s->fp);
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
    putchar(zero_term ? '\0' : '\n');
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
    putchar(zero_term ? '\0' : '\n');
}

static const char *jfield(const struct line *l, long long jf)
{
    const char *v = get_field(l, jf);
    return v ? v : "";
}

struct group {
    struct line *v;
    size_t n, cap;
};

static void group_add(struct group *g, struct line *ln)
{
    if (g->n == g->cap) {
        g->cap = g->cap ? g->cap * 2 : 8;
        g->v = cu_xrealloc(g->v, g->cap * sizeof *g->v);
    }
    g->v[g->n++] = *ln;
    ln->buf = NULL;
    ln->f = NULL;
    ln->nf = 0;
}

static void group_free(struct group *g)
{
    size_t i;
    for (i = 0; i < g->n; i++) free_line(&g->v[i]);
    free(g->v);
    g->v = NULL;
    g->n = g->cap = 0;
}

/* Take the current line from a source into a group, then advance the source. */
static void take_group(struct src *s, struct group *g, long long jf, const char *key)
{
    group_add(g, &s->cur);
    if (!src_next(s)) return;
    while (s->have && key_cmp(jfield(&s->cur, jf), key) == 0)
        group_add(g, &s->cur), src_next(s);
}

int main(int argc, char **argv)
{
    int opt, status = 0;
    struct src s1, s2;
    struct group g1, g2;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    while ((opt = getopt(argc, argv, "a:e:o:t:v:1:2:iz")) != -1) {
        switch (opt) {
        case 'i': ignore_case = 1; break;
        case 'z': zero_term = 1; break;
        case 'a': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || (v != 1 && v != 2)) { cu_error(2, 0, "invalid file number '%s'", optarg); return 2; }
            if (v == 1) a1 = 1; else a2 = 1;
            break;
        }
        case 'e': empty_str = optarg; break;
        case 'o':
            have_out = 1;
            if (parse_outspec(optarg) != 0) { cu_error(2, 0, "invalid outspec '%s'", optarg); return 2; }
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
    if (src_open(&s1, argv[optind]) != 0) return 1;
    if (src_open(&s2, argv[optind + 1]) != 0) {
        src_close(&s1);
        free(outs);
        return 1;
    }
    memset(&g1, 0, sizeof g1);
    memset(&g2, 0, sizeof g2);
    while (s1.have || s2.have) {
        int c;
        if (!s1.have) c = 1;
        else if (!s2.have) c = -1;
        else {
            int r = key_cmp(jfield(&s1.cur, jf1), jfield(&s2.cur, jf2));
            c = (r > 0) - (r < 0);
        }
        if (c < 0) {
            if (a1 || v1) emit_unpaired(&s1.cur, 1);
            src_next(&s1);
        } else if (c > 0) {
            if (a2 || v2) emit_unpaired(&s2.cur, 2);
            src_next(&s2);
        } else {
            char *key1 = cu_xstrdup(jfield(&s1.cur, jf1));
            char *key2 = cu_xstrdup(jfield(&s2.cur, jf2));
            take_group(&s1, &g1, jf1, key1);
            take_group(&s2, &g2, jf2, key2);
            if (!(v1 || v2)) {
                size_t a, b;
                for (a = 0; a < g1.n; a++)
                    for (b = 0; b < g2.n; b++)
                        emit_joined(&g1.v[a], &g2.v[b]);
            }
            group_free(&g1);
            group_free(&g2);
            free(key1);
            free(key2);
        }
        if (s1.err || s2.err) { status = 1; break; }
    }
    group_free(&g1);
    group_free(&g2);
    if ((fflush(stdout) != 0 || ferror(stdout)) && status == 0) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    src_close(&s1);
    src_close(&s2);
    free(outs);
    return status;
}
