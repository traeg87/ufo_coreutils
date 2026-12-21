#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct flags {
    int b, d, f, i, n;
};

struct key {
    long long f1, c1, f2, c2;
    struct flags fl;
    int rev;
};

static struct flags gflags;
static int grev, unique_flag, check_flag, check_quiet, merge_flag;
static int delim = -1;
static struct key *keys;
static size_t nkeys;
static const char *out_path;
static char **key_specs;
static size_t nspecs, cap_specs;

static int blank_ch(unsigned char c) { return c == ' ' || c == '\t'; }

static void field_bounds(const char *s, long long field, size_t *fs, size_t *fe)
{
    size_t len = strlen(s);
    if (delim >= 0) {
        long long f;
        size_t i = 0;
        if (field <= 1) { *fs = 0; }
        else {
            for (f = 1; f < field; f++) {
                const char *q = strchr(s + i, delim);
                if (!q) { *fs = *fe = len; return; }
                i = (size_t)(q - s) + 1;
            }
            *fs = i;
        }
        {
            const char *q = strchr(s + i, delim);
            *fe = q ? (size_t)(q - s) : len;
        }
        if (*fs > len) *fs = len;
        if (*fe > len) *fe = len;
    } else {
        size_t i = 0;
        long long f;
        if (field <= 1) {
            /* Field 1 starts at the beginning and includes leading blanks. */
            *fs = 0;
            while (i < len && blank_ch((unsigned char)s[i])) i++;
            while (i < len && !blank_ch((unsigned char)s[i])) i++;
            *fe = i;
            return;
        }
        while (i < len && blank_ch((unsigned char)s[i])) i++;
        while (i < len && !blank_ch((unsigned char)s[i])) i++;
        for (f = 2; f <= field; f++) {
            if (f == field) {
                /* Later fields include the blanks after the previous field. */
                *fs = i;
                while (i < len && blank_ch((unsigned char)s[i])) i++;
                while (i < len && !blank_ch((unsigned char)s[i])) i++;
                *fe = i;
                return;
            }
            while (i < len && blank_ch((unsigned char)s[i])) i++;
            while (i < len && !blank_ch((unsigned char)s[i])) i++;
        }
        *fs = *fe = len;
    }
}

static void key_bounds(const char *s, const struct key *k, size_t *st, size_t *en)
{
    size_t fs, fe, start, end;
    field_bounds(s, k->f1, &fs, &fe);
    if (k->c1 > 0) {
        long long avail = (long long)(fe - fs);
        long long off = k->c1 - 1;
        if (off > avail) off = avail;
        start = fs + (size_t)off;
    } else {
        start = fs;
    }
    if (k->f2 <= 0) {
        end = strlen(s);
    } else {
        size_t fs2, fe2;
        field_bounds(s, k->f2, &fs2, &fe2);
        if (k->c2 > 0) {
            long long avail = (long long)(fe2 - fs2);
            long long off = k->c2;
            if (off > avail) off = avail;
            end = fs2 + (size_t)off;
        } else {
            end = fe2;
        }
    }
    if (end < start) end = start;
    if (k->fl.b) {
        while (start < end && blank_ch((unsigned char)s[start])) start++;
        while (end > start && blank_ch((unsigned char)s[end - 1])) end--;
    }
    *st = start;
    *en = end;
}

static long double numeric_value(const char *s, size_t st, size_t en)
{
    char *tmp = cu_xstrndup(s + st, en - st);
    char *p = tmp;
    char *end;
    long double v;
    char *q;
    int digits = 0;
    while (*p == ' ' || *p == '\t') p++;
    q = p;
    if (*q == '+' || *q == '-') q++;
    while (*q >= '0' && *q <= '9') { q++; digits++; }
    if (*q == '.') {
        q++;
        while (*q >= '0' && *q <= '9') { q++; digits++; }
    }
    if (digits == 0) { free(tmp); return 0.0L; }
    *q = '\0';
    errno = 0;
    v = strtold(p, &end);
    if (end == p) v = 0.0L;
    free(tmp);
    return v;
}

static char *filter_key(const char *s, size_t st, size_t en, const struct flags *fl)
{
    char *out = cu_xmalloc(en - st + 1);
    size_t i, w = 0;
    for (i = st; i < en; i++) {
        unsigned char c = (unsigned char)s[i];
        if (fl->d && !(isalnum(c) || blank_ch(c))) continue;
        if (fl->i && !isprint(c)) continue;
        if (fl->f) c = (unsigned char)toupper(c);
        out[w++] = (char)c;
    }
    out[w] = '\0';
    return out;
}

static int key_compare(const char *a, const char *b, const struct key *k)
{
    size_t sa, ea, sb, eb;
    int r;
    key_bounds(a, k, &sa, &ea);
    key_bounds(b, k, &sb, &eb);
    if (k->fl.n) {
        long double va = numeric_value(a, sa, ea);
        long double vb = numeric_value(b, sb, eb);
        r = (va > vb) - (va < vb);
    } else {
        char *fa = filter_key(a, sa, ea, &k->fl);
        char *fb = filter_key(b, sb, eb, &k->fl);
        r = strcoll(fa, fb);
        r = (r > 0) - (r < 0);
        free(fa);
        free(fb);
    }
    return k->rev ? -r : r;
}

static int whole_line_compare_keyonly(const char *a, const char *b)
{
    if (nkeys > 0) {
        size_t i;
        for (i = 0; i < nkeys; i++) {
            int r = key_compare(a, b, &keys[i]);
            if (r) return r;
        }
        return 0;
    }
    {
        struct key k;
        memset(&k, 0, sizeof k);
        k.fl = gflags;
        k.rev = grev;
        return key_compare(a, b, &k);
    }
}

static int line_compare(const char *a, const char *b)
{
    int r = whole_line_compare_keyonly(a, b);
    if (r) return r;
    if (unique_flag) return 0;
    r = strcmp(a, b);
    r = (r > 0) - (r < 0);
    if (grev) r = -r;
    return r;
}

static void add_key_spec(const char *s)
{
    if (nspecs == cap_specs) {
        cap_specs = cap_specs ? cap_specs * 2 : 8;
        key_specs = cu_xrealloc(key_specs, cap_specs * sizeof *key_specs);
    }
    key_specs[nspecs++] = cu_xstrdup(s);
}

static int parse_pos(const char **pp, long long *out, int allow_zero)
{
    long long v = 0;
    const char *p = *pp;
    if (*p < '0' || *p > '9') return -1;
    while (*p >= '0' && *p <= '9') {
        int d = *p - '0';
        if (v > (LLONG_MAX - d) / 10) return -1;
        v = v * 10 + d;
        p++;
    }
    if (v == 0 && !allow_zero) return -1;
    *pp = p;
    *out = v;
    return 0;
}

static int parse_key(const char *spec, struct key *k)
{
    const char *p = spec;
    int saw_r = 0;
    memset(k, 0, sizeof *k);
    k->fl = gflags;
    if (parse_pos(&p, &k->f1, 0) != 0) return -1;
            if (*p == '.') {
            p++;
            if (parse_pos(&p, &k->c1, 0) != 0) return -1;
        }
    while (*p && *p != ',') {
        switch (*p) {
        case 'b': k->fl.b = 1; break;
        case 'd': k->fl.d = 1; break;
        case 'f': k->fl.f = 1; break;
        case 'i': k->fl.i = 1; break;
        case 'n': k->fl.n = 1; break;
        case 'r': saw_r = 1; break;
        default: return -1;
        }
        p++;
    }
    if (*p == ',') {
        p++;
        if (parse_pos(&p, &k->f2, 0) != 0) return -1;
        if (*p == '.') {
            p++;
            if (parse_pos(&p, &k->c2, 0) != 0) return -1;
        }
        while (*p) {
            switch (*p) {
            case 'b': k->fl.b = 1; break;
            case 'd': k->fl.d = 1; break;
            case 'f': k->fl.f = 1; break;
            case 'i': k->fl.i = 1; break;
            case 'n': k->fl.n = 1; break;
            case 'r': saw_r = 1; break;
            default: return -1;
            }
            p++;
        }
    }
    k->rev = saw_r ? 1 : grev;
    return 0;
}

struct lines {
    char **v;
    size_t n, cap;
};

static int read_lines(const char *path, struct lines *out)
{
    FILE *fp;
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    int is_stdin = (!path || strcmp(path, "-") == 0);

    if (is_stdin) fp = stdin;
    else {
        fp = fopen(path, "r");
        if (!fp) { cu_error(0, errno, "%s", path); return -1; }
    }
    while ((len = getline(&line, &cap, fp)) >= 0) {
        if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';
        if (out->n == out->cap) {
            out->cap = out->cap ? out->cap * 2 : 1024;
            out->v = cu_xrealloc(out->v, out->cap * sizeof *out->v);
        }
        out->v[out->n++] = cu_xstrdup(line);
    }
    if (ferror(fp)) {
        cu_error(0, errno, "%s: read error", is_stdin ? "standard input" : path);
        free(line);
        if (!is_stdin) fclose(fp);
        return -1;
    }
    free(line);
    if (!is_stdin) fclose(fp);
    return 0;
}

static int qcmp(const void *a, const void *b)
{
    const char *sa = *(const char *const *)a;
    const char *sb = *(const char *const *)b;
    return line_compare(sa, sb);
}


struct merge_src {
    FILE *fp;
    char *line;
    size_t cap;
    int active;
};

static int read_next_line(struct merge_src *m)
{
    ssize_t len = getline(&m->line, &m->cap, m->fp);
    if (len < 0) {
        if (ferror(m->fp)) {
            cu_error(0, errno, "read error");
            return -1;
        }
        m->active = 0;
        return 0;
    }
    if (len > 0 && m->line[len - 1] == '\n') m->line[--len] = '\0';
    m->active = 1;
    return 0;
}

/* Streaming k-way merge for -m. Returns 0 on success, 2 on I/O error. */
static int merge_streams(int nfiles, char **files, const char *opath)
{
    struct merge_src *src = cu_xcalloc((size_t)(nfiles > 0 ? nfiles : 1), sizeof *src);
    int n = 0, i, rc = 0;
    FILE *out = stdout;
    int is_stdout = 1;
    char *prev = NULL;

    if (nfiles == 0) {
        src[0].fp = stdin;
        n = 1;
    } else {
        for (i = 0; i < nfiles; i++) {
            if (strcmp(files[i], "-") == 0) src[n].fp = stdin;
            else {
                src[n].fp = fopen(files[i], "r");
                if (!src[n].fp) { cu_error(0, errno, "%s", files[i]); rc = 2; continue; }
            }
            n++;
        }
    }
    for (i = 0; i < n; i++) {
        if (read_next_line(&src[i]) != 0) { rc = 2; break; }
    }
    if (rc == 0 && opath && strcmp(opath, "-") != 0) {
        out = fopen(opath, "w");
        if (!out) { cu_error(2, errno, "%s", opath); rc = 2; }
        else is_stdout = 0;
    }
    while (rc == 0) {
        int best = -1;
        for (i = 0; i < n; i++) {
            if (!src[i].active) continue;
            if (best < 0 || line_compare(src[i].line, src[best].line) < 0)
                best = i;
        }
        if (best < 0) break;
        if (unique_flag && prev && whole_line_compare_keyonly(prev, src[best].line) == 0) {
            /* duplicate key: skip */
        } else {
            if (fputs(src[best].line, out) == EOF || fputc('\n', out) == EOF) {
                cu_error(0, errno, "write error");
                rc = 2;
                break;
            }
            if (unique_flag) {
                free(prev);
                prev = cu_xstrdup(src[best].line);
            }
        }
        if (read_next_line(&src[best]) != 0) { rc = 2; break; }
    }
    free(prev);
    for (i = 0; i < n; i++) {
        free(src[i].line);
        if (src[i].fp && src[i].fp != stdin) fclose(src[i].fp);
    }
    free(src);
    if (is_stdout) {
        if ((fflush(stdout) != 0 || ferror(stdout)) && rc == 0) { cu_error(0, errno, "write error"); rc = 2; }
    } else if (out && fclose(out) != 0 && rc == 0) {
        cu_error(0, errno, "%s", opath);
        rc = 2;
    }
    return rc;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    struct lines lines = { NULL, 0, 0 };
    int nfiles;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    while ((opt = getopt(argc, argv, "bcCdfik:mno:rt:u")) != -1) {
        switch (opt) {
        case 'b': gflags.b = 1; break;
        case 'c': check_flag = 1; break;
        case 'C': check_flag = 1; check_quiet = 1; break;
        case 'd': gflags.d = 1; break;
        case 'f': gflags.f = 1; break;
        case 'i': gflags.i = 1; break;
        case 'k': add_key_spec(optarg); break;
        case 'm': merge_flag = 1; break;
        case 'n': gflags.n = 1; break;
        case 'o': out_path = optarg; break;
        case 'r': grev = 1; break;
        case 't':
            if (strlen(optarg) != 1) {
                cu_error(2, 0, "field delimiter must be a single character");
                return 2;
            }
            delim = (unsigned char)optarg[0];
            break;
        case 'u': unique_flag = 1; break;
        default: return 2;
        }
    }
    if (check_flag && (out_path || argc - optind > 1)) {
        if (argc - optind > 1 || out_path) {
            cu_error(2, 0, "-c/-C does not accept -o or multiple files");
            return 2;
        }
    }
    if (nspecs > 0) {
        keys = cu_xcalloc(nspecs, sizeof *keys);
        for (i = 0; i < (int)nspecs; i++) {
            if (parse_key(key_specs[i], &keys[nkeys]) != 0) {
                cu_error(2, 0, "invalid key definition '%s'", key_specs[i]);
                return 2;
            }
            nkeys++;
        }
    }
    nfiles = argc - optind;
    if (merge_flag && !check_flag) {
        int can_stream = 1;
        if (out_path && strcmp(out_path, "-") != 0) {
            for (i = optind; i < argc; i++) {
                if (strcmp(argv[i], out_path) == 0) { can_stream = 0; break; }
            }
        }
        if (can_stream) {
            int rc = merge_streams(nfiles, argv + optind, out_path);
            for (i = 0; i < (int)nspecs; i++) free(key_specs[i]);
            free(key_specs);
            free(keys);
            return rc;
        }
    }
    if (check_flag) {
        const char *path = nfiles > 0 ? argv[optind] : NULL;
        if (read_lines(path, &lines) != 0) return 2;
        for (i = 1; i < (int)lines.n; i++) {
            int bad;
            if (unique_flag)
                bad = whole_line_compare_keyonly(lines.v[i - 1], lines.v[i]) >= 0;
            else
                bad = line_compare(lines.v[i - 1], lines.v[i]) > 0;
            if (bad) {
                if (!check_quiet)
                    fprintf(stderr, "%s: %s:%d: disorder: %s\n", cu_prog,
                            path ? path : "-", i + 1, lines.v[i]);
                for (i = 0; i < (int)lines.n; i++) free(lines.v[i]);
                free(lines.v);
                return 1;
            }
        }
        for (i = 0; i < (int)lines.n; i++) free(lines.v[i]);
        free(lines.v);
        return 0;
    }
    if (nfiles == 0) {
        if (read_lines(NULL, &lines) != 0) return 2;
    } else {
        for (i = optind; i < argc; i++) {
            if (read_lines(argv[i], &lines) != 0) status = 2;
        }
    }
    if (lines.n > 0) qsort(lines.v, lines.n, sizeof *lines.v, qcmp);
    {
        FILE *out = stdout;
        int is_stdout = 1;
        if (out_path && strcmp(out_path, "-") != 0) {
            out = fopen(out_path, "w");
            if (!out) { cu_error(2, errno, "%s", out_path); return 2; }
            is_stdout = 0;
        }
        for (i = 0; i < (int)lines.n; i++) {
            if (unique_flag && i > 0 &&
                whole_line_compare_keyonly(lines.v[i - 1], lines.v[i]) == 0)
                continue;
            fputs(lines.v[i], out);
            fputc('\n', out);
        }
        if (is_stdout) {
            if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 2; }
        } else if (fclose(out) != 0) {
            cu_error(0, errno, "%s", out_path);
            status = 2;
        }
    }
    for (i = 0; i < (int)lines.n; i++) free(lines.v[i]);
    free(lines.v);
    for (i = 0; i < (int)nspecs; i++) free(key_specs[i]);
    free(key_specs);
    free(keys);
    return status;
}
