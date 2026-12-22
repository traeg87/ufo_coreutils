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
    int b, d, f, i, n, v, g, h, M, R;
};

struct key {
    long long f1, c1, f2, c2;
    struct flags fl;
    int rev;
};

static struct flags gflags;
static int grev, unique_flag, check_flag, check_quiet, merge_flag;
static int stable_flag, zero_term, debug_flag;
static const char *temp_dir_opt, *files0_from;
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

static int version_cmp(const char *a, const char *b)
{
    const unsigned char *p = (const unsigned char *)a;
    const unsigned char *q = (const unsigned char *)b;
    while (*p && *q) {
        if (*p == '~' || *q == '~') {
            if (*p != *q) return *p == '~' ? -1 : 1;
            p++; q++;
            continue;
        }
        if (isdigit(*p) && isdigit(*q)) {
            const unsigned char *ps = p, *qs = q;
            size_t pl, ql;
            while (*p == '0') p++;
            while (*q == '0') q++;
            ps = p; qs = q;
            while (isdigit(*p)) p++;
            while (isdigit(*q)) q++;
            pl = (size_t)(p - ps); ql = (size_t)(q - qs);
            if (pl != ql) return pl < ql ? -1 : 1;
            {
                int c = memcmp(ps, qs, pl);
                if (c != 0) return c < 0 ? -1 : 1;
            }
            continue;
        }
        if (*p != *q) return *p < *q ? -1 : 1;
        p++; q++;
    }
    if (*p == '~' || *q == '~') return *p == '~' ? -1 : 1;
    if (*p == *q) return 0;
    return *p ? 1 : -1;
}

static int c_collate;

static int plain_compare(const char *a, const char *b)
{
    int r = c_collate ? strcmp(a, b) : strcoll(a, b);
    return (r > 0) - (r < 0);
}

static unsigned long long hash_key(const char *s, size_t st, size_t en)
{
    unsigned long long h = 1469598103934665603ULL;
    size_t i;
    for (i = st; i < en; i++) {
        h ^= (unsigned char)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static long double human_value(const char *s, size_t st, size_t en)
{
    char *tmp = cu_xstrndup(s + st, en - st);
    char *p = tmp, *end;
    long double v;
    int exp = 0;
    while (*p == ' ' || *p == '\t') p++;
    errno = 0;
    v = strtold(p, &end);
    if (end == p) { free(tmp); return 0.0L; }
    while (*end == ' ' || *end == '\t') end++;
    switch (*end) {
    case 'k': case 'K': exp = 1; break;
    case 'm': case 'M': exp = 2; break;
    case 'g': case 'G': exp = 3; break;
    case 't': case 'T': exp = 4; break;
    case 'p': case 'P': exp = 5; break;
    case 'e': case 'E': exp = 6; break;
    case 'z': case 'Z': exp = 7; break;
    case 'y': case 'Y': exp = 8; break;
    default: break;
    }
    while (exp-- > 0) v *= 1024.0L;
    free(tmp);
    return v;
}

static int month_rank(const char *s, size_t st, size_t en)
{
    static const char *names[] = { "jan", "feb", "mar", "apr", "may", "jun",
                                    "jul", "aug", "sep", "oct", "nov", "dec" };
    char b[4];
    size_t i, j;
    while (st < en && (s[st] == ' ' || s[st] == '\t')) st++;
    for (j = 0; j < 3 && st + j < en; j++) b[j] = (char)tolower((unsigned char)s[st + j]);
    b[j] = '\0';
    if (j < 3) return 0;
    for (i = 0; i < 12; i++) if (strcmp(b, names[i]) == 0) return (int)i + 1;
    return 0;
}

static int key_compare(const char *a, const char *b, const struct key *k)
{
    size_t sa, ea, sb, eb;
    int r;
    key_bounds(a, k, &sa, &ea);
    key_bounds(b, k, &sb, &eb);
    if (!k->fl.v && !k->fl.n && !k->fl.b && !k->fl.d && !k->fl.f && !k->fl.i &&
        !k->fl.g && !k->fl.h && !k->fl.M && !k->fl.R &&
        ea == strlen(a + sa) && eb == strlen(b + sb)) {
        r = plain_compare(a + sa, b + sb);
        return k->rev ? -r : r;
    }
    if (k->fl.g) {
        char *fa = cu_xstrndup(a + sa, ea - sa);
        char *fb = cu_xstrndup(b + sb, eb - sb);
        char *pa = fa, *pb = fb;
        long double va, vb;
        while (*pa == ' ' || *pa == '\t') pa++;
        while (*pb == ' ' || *pb == '\t') pb++;
        va = strtold(pa, NULL);
        vb = strtold(pb, NULL);
        free(fa);
        free(fb);
        r = (va > vb) - (va < vb);
    } else if (k->fl.h) {
        long double va = human_value(a, sa, ea);
        long double vb = human_value(b, sb, eb);
        r = (va > vb) - (va < vb);
    } else if (k->fl.M) {
        r = month_rank(a, sa, ea) - month_rank(b, sb, eb);
    } else if (k->fl.R) {
        unsigned long long ha = hash_key(a, sa, ea);
        unsigned long long hb = hash_key(b, sb, eb);
        r = (ha > hb) - (ha < hb);
    } else if (k->fl.v) {
        char *fa = cu_xstrndup(a + sa, ea - sa);
        char *fb = cu_xstrndup(b + sb, eb - sb);
        r = version_cmp(fa, fb);
        free(fa);
        free(fb);
    } else if (k->fl.n) {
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
    int r;
    if (nkeys == 0 && !gflags.b && !gflags.d && !gflags.f && !gflags.i &&
        !gflags.n && !gflags.v && !gflags.g && !gflags.h && !gflags.M && !gflags.R) {
        r = plain_compare(a, b);
        return grev ? -r : r;
    }
    r = whole_line_compare_keyonly(a, b);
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
        case 'V': k->fl.v = 1; break;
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
            case 'g': k->fl.g = 1; break;
            case 'h': k->fl.h = 1; break;
            case 'M': k->fl.M = 1; break;
            case 'R': k->fl.R = 1; break;
            case 'V': k->fl.v = 1; break;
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

static int qcmp(const void *a, const void *b)
{
    const char *sa = *(const char *const *)a;
    const char *sb = *(const char *const *)b;
    return line_compare(sa, sb);
}

static void stable_sort(char **v, char **tmp, size_t n)
{
    size_t mid, i, j, k;
    if (n < 2) return;
    mid = n / 2;
    stable_sort(v, tmp, mid);
    stable_sort(v + mid, tmp, n - mid);
    i = 0; j = mid; k = 0;
    while (i < mid && j < n) {
        if (line_compare(v[i], v[j]) <= 0) tmp[k++] = v[i++];
        else tmp[k++] = v[j++];
    }
    while (i < mid) tmp[k++] = v[i++];
    while (j < n) tmp[k++] = v[j++];
    memcpy(v, tmp, n * sizeof *v);
}

static void sort_lines(char **v, size_t n)
{
    if (stable_flag && n > 1) {
        char **tmp = cu_xmalloc(n * sizeof *tmp);
        stable_sort(v, tmp, n);
        free(tmp);
    } else if (n > 1) {
        qsort(v, n, sizeof *v, qcmp);
    }
}

struct merge_src {
    FILE *fp;
    char *line;
    size_t cap;
    int active;
};

static int read_next_line(struct merge_src *m)
{
    ssize_t len = getdelim(&m->line, &m->cap, zero_term ? '\0' : '\n', m->fp);
    if (len < 0) {
        if (ferror(m->fp)) {
            cu_error(0, errno, "read error");
            return -1;
        }
        m->active = 0;
        return 0;
    }
    if (len > 0 && m->line[len - 1] == (zero_term ? '\0' : '\n')) m->line[--len] = '\0';
    m->active = 1;
    return 0;
}

/* Streaming k-way merge. Returns 0 on success, 2 on I/O error. */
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
            if (fputs(src[best].line, out) == EOF || fputc(zero_term ? '\0' : '\n', out) == EOF) {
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

/* External merge support. Chunks larger than the memory limit are sorted and
   written to temporary files, then merged in streaming passes. */
static char **tmp_files;
static size_t ntmp_files, cap_tmp_files;
static size_t cur_mem;
static size_t mem_limit = 32u * 1024u * 1024u;

static void remember_tmp(char *path)
{
    if (ntmp_files == cap_tmp_files) {
        cap_tmp_files = cap_tmp_files ? cap_tmp_files * 2 : 8;
        tmp_files = cu_xrealloc(tmp_files, cap_tmp_files * sizeof *tmp_files);
    }
    tmp_files[ntmp_files++] = path;
}

static char *make_temp_path(void)
{
    const char *dir = temp_dir_opt ? temp_dir_opt : getenv("TMPDIR");
    size_t dl;
    char *tmpl;
    int fd;
    if (!dir || !*dir) dir = "/tmp";
    dl = strlen(dir);
    while (dl > 1 && dir[dl - 1] == '/') dl--;
    tmpl = cu_xmalloc(dl + 16);
    memcpy(tmpl, dir, dl);
    memcpy(tmpl + dl, "/sortXXXXXX", 12);
    fd = mkstemp(tmpl);
    if (fd < 0) {
        cu_error(0, errno, "cannot create temporary file");
        free(tmpl);
        return NULL;
    }
    close(fd);
    return tmpl;
}

static void clear_lines(struct lines *lines)
{
    size_t i;
    for (i = 0; i < lines->n; i++) free(lines->v[i]);
    lines->n = 0;
    cur_mem = 0;
}

static void cleanup_tmp(void)
{
    size_t i;
    for (i = 0; i < ntmp_files; i++) {
        unlink(tmp_files[i]);
        free(tmp_files[i]);
    }
    ntmp_files = 0;
}

static int spill_chunk(struct lines *lines)
{
    char *path;
    FILE *fp;
    size_t i;
    if (lines->n == 0) return 0;
    sort_lines(lines->v, lines->n);
    path = make_temp_path();
    if (!path) return -1;
    fp = fopen(path, "w");
    if (!fp) {
        cu_error(0, errno, "%s", path);
        free(path);
        return -1;
    }
    for (i = 0; i < lines->n; i++) {
        if (fputs(lines->v[i], fp) == EOF || fputc(zero_term ? '\0' : '\n', fp) == EOF) {
            cu_error(0, errno, "%s", path);
            fclose(fp);
            unlink(path);
            free(path);
            return -1;
        }
    }
    if (fclose(fp) != 0) {
        cu_error(0, errno, "%s", path);
        unlink(path);
        free(path);
        return -1;
    }
    remember_tmp(path);
    clear_lines(lines);
    return 0;
}

static int append_line(struct lines *lines, const char *s, size_t len)
{
    if (lines->n == lines->cap) {
        lines->cap = lines->cap ? lines->cap * 2 : 1024;
        lines->v = cu_xrealloc(lines->v, lines->cap * sizeof *lines->v);
    }
    lines->v[lines->n++] = cu_xstrndup(s, len);
    cur_mem += len + 1;
    return 0;
}

static int read_sort_input(const char *path, struct lines *lines)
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
    while ((len = getdelim(&line, &cap, zero_term ? '\0' : '\n', fp)) >= 0) {
        if (len > 0 && line[len - 1] == (zero_term ? '\0' : '\n')) line[--len] = '\0';
        append_line(lines, line, (size_t)len);
        if (cur_mem >= mem_limit && lines->n > 1) {
            if (spill_chunk(lines) != 0) {
                free(line);
                if (!is_stdin) fclose(fp);
                return -1;
            }
        }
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

static int merge_temp_files(void)
{
    char **files;
    size_t n = ntmp_files, i;
    int rc = 0;
    if (n == 0) return 0;
    files = cu_xmalloc(n * sizeof *files);
    for (i = 0; i < n; i++) files[i] = cu_xstrdup(tmp_files[i]);
    while (n > 64) {
        size_t nn = 0, j = 0, k;
        char **next = cu_xmalloc(((n + 63) / 64) * sizeof *next);
        while (j < n) {
            size_t cnt = n - j < 64 ? n - j : 64;
            char *outpath;
            outpath = make_temp_path();
            if (!outpath) { rc = 2; break; }
            rc = merge_streams((int)cnt, files + j, outpath);
            if (rc != 0) { free(outpath); break; }
            for (k = j; k < j + cnt; k++) {
                unlink(files[k]);
                free(files[k]);
            }
            next[nn++] = outpath;
            j += cnt;
        }
        if (rc != 0) {
            for (k = j; k < n; k++) { unlink(files[k]); free(files[k]); }
            free(files);
            files = next;
            n = nn;
            for (k = 0; k < n; k++) { unlink(files[k]); free(files[k]); }
            free(files);
            cleanup_tmp();
            return rc;
        }
        free(files);
        files = next;
        n = nn;
    }
    rc = merge_streams((int)n, files, out_path);
    for (i = 0; i < n; i++) {
        unlink(files[i]);
        free(files[i]);
    }
    free(files);
    cleanup_tmp();
    return rc;
}

static int write_sorted(struct lines *lines)
{
    FILE *out = stdout;
    int is_stdout = 1, status = 0;
    size_t i;
    sort_lines(lines->v, lines->n);
    if (out_path && strcmp(out_path, "-") != 0) {
        out = fopen(out_path, "w");
        if (!out) { cu_error(2, errno, "%s", out_path); return 2; }
        is_stdout = 0;
    }
    for (i = 0; i < lines->n; i++) {
        if (unique_flag && i > 0 &&
            whole_line_compare_keyonly(lines->v[i - 1], lines->v[i]) == 0)
            continue;
        if (fputs(lines->v[i], out) == EOF || fputc(zero_term ? '\0' : '\n', out) == EOF) {
            cu_error(0, errno, "write error");
            status = 2;
            break;
        }
    }
    if (is_stdout) {
        if ((fflush(stdout) != 0 || ferror(stdout)) && status == 0) {
            cu_error(0, errno, "write error");
            status = 2;
        }
    } else if (fclose(out) != 0 && status == 0) {
        cu_error(0, errno, "%s", out_path);
        status = 2;
    }
    return status;
}

static int check_file(const char *path)
{
    FILE *fp;
    char *line = NULL, *prev = NULL;
    size_t cap = 0;
    ssize_t len;
    unsigned long long lineno = 0;
    int is_stdin = (!path || strcmp(path, "-") == 0);
    if (is_stdin) fp = stdin;
    else {
        fp = fopen(path, "r");
        if (!fp) { cu_error(0, errno, "%s", path); return 2; }
    }
    while ((len = getdelim(&line, &cap, zero_term ? '\0' : '\n', fp)) >= 0) {
        int bad;
        if (len > 0 && line[len - 1] == (zero_term ? '\0' : '\n')) line[--len] = '\0';
        lineno++;
        if (prev) {
            if (unique_flag)
                bad = whole_line_compare_keyonly(prev, line) >= 0;
            else
                bad = line_compare(prev, line) > 0;
            if (bad) {
                if (!check_quiet)
                    fprintf(stderr, "%s: %s:%llu: disorder: %s\n", cu_prog,
                            path ? path : "-", lineno, line);
                free(prev);
                free(line);
                if (!is_stdin) fclose(fp);
                return 1;
            }
            free(prev);
        }
        prev = cu_xstrdup(line);
    }
    free(prev);
    if (ferror(fp)) {
        cu_error(0, errno, "%s: read error", is_stdin ? "standard input" : path);
        free(line);
        if (!is_stdin) fclose(fp);
        return 2;
    }
    free(line);
    if (!is_stdin) fclose(fp);
    return 0;
}

static int read_files0_list(char ***out, int *outn)
{
    FILE *fp = strcmp(files0_from, "-") == 0 ? stdin : fopen(files0_from, "r");
    char *buf = NULL, **arr = NULL;
    size_t cap = 0;
    ssize_t len;
    int n = 0, capn = 0;
    if (!fp) { cu_error(0, errno, "%s", files0_from); return -1; }
    while ((len = getdelim(&buf, &cap, '\0', fp)) >= 0) {
        if (len > 0 && buf[len - 1] == '\0') len--;
        if (len == 0) continue;
        if (n == capn) {
            capn = capn ? capn * 2 : 8;
            arr = cu_xrealloc(arr, (size_t)capn * sizeof *arr);
        }
        arr[n++] = cu_xstrndup(buf, (size_t)len);
    }
    if (ferror(fp)) { cu_error(0, errno, "%s: read error", files0_from); free(buf); if (fp != stdin) fclose(fp); free(arr); return -1; }
    free(buf);
    if (fp != stdin) fclose(fp);
    *out = arr;
    *outn = n;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    struct lines lines = { NULL, 0, 0 };
    int nfiles;
    char **file_list = NULL;
    int files0_alloc = 0;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    {
        const char *col = setlocale(LC_COLLATE, NULL);
        if (col && (strcmp(col, "C") == 0 || strcmp(col, "POSIX") == 0 ||
                    strcmp(col, "C.UTF-8") == 0 || strcmp(col, "C.utf8") == 0))
            c_collate = 1;
    }
    {
        const char *ml = getenv("CU_SORT_MEM");
        long long v;
        if (ml && cu_parse_ll(ml, &v) == 0 && v > 0)
            mem_limit = (size_t)v;
    }
    while ((opt = getopt(argc, argv, "bcCdfgMhik:mno:rRsS:t:T:uVDzF:B:")) != -1) {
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
        case 'g': gflags.g = 1; break;
        case 'h': gflags.h = 1; break;
        case 'M': gflags.M = 1; break;
        case 'R': gflags.R = 1; break;
        case 'o': out_path = optarg; break;
        case 'r': grev = 1; break;
        case 's': stable_flag = 1; break;
        case 'z': zero_term = 1; break;
        case 'D': debug_flag = 1; break;
        case 'T': temp_dir_opt = optarg; break;
        case 'S': (void)optarg; break;
        case 'B': (void)optarg; break;
        case 'F': files0_from = optarg; break;
        case 't':
            if (strlen(optarg) != 1) {
                cu_error(2, 0, "field delimiter must be a single character");
                return 2;
            }
            delim = (unsigned char)optarg[0];
            break;
        case 'u': unique_flag = 1; break;
        case 'V': gflags.v = 1; break;
        default: return 2;
        }
    }
    (void)debug_flag;
    if (files0_from && argc - optind > 0) {
        cu_error(2, 0, "extra operand with --files0-from");
        return 2;
    }
    if (check_flag && (out_path || argc - optind > 1)) {
        cu_error(2, 0, "-c/-C does not accept -o or multiple files");
        return 2;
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
    if (files0_from) {
        if (read_files0_list(&file_list, &nfiles) != 0) {
            for (i = 0; i < (int)nspecs; i++) free(key_specs[i]);
            free(key_specs);
            free(keys);
            return 2;
        }
        files0_alloc = 1;
    } else {
        nfiles = argc - optind;
        file_list = argv + optind;
    }
    if (merge_flag && !check_flag) {
        int can_stream = 1;
        if (out_path && strcmp(out_path, "-") != 0) {
            for (i = 0; i < nfiles; i++) {
                if (strcmp(file_list[i], out_path) == 0) { can_stream = 0; break; }
            }
        }
        if (can_stream) {
            int rc = merge_streams(nfiles, file_list, out_path);
            for (i = 0; i < (int)nspecs; i++) free(key_specs[i]);
            free(key_specs);
            free(keys);
            return rc;
        }
    }
    if (check_flag) {
        const char *path = nfiles > 0 ? file_list[0] : NULL;
        status = check_file(path);
        for (i = 0; i < (int)nspecs; i++) free(key_specs[i]);
        free(key_specs);
        free(keys);
        return status;
    }
    if (nfiles == 0) {
        if (read_sort_input(NULL, &lines) != 0) status = 2;
    } else {
        for (i = 0; i < nfiles; i++) {
            if (read_sort_input(file_list[i], &lines) != 0) status = 2;
        }
    }
    if (files0_alloc) {
        for (i = 0; i < nfiles; i++) free(file_list[i]);
        free(file_list);
    }
    if (status == 0) {
        if (ntmp_files > 0) {
            if (spill_chunk(&lines) != 0) status = 2;
            else status = merge_temp_files();
        } else {
            status = write_sorted(&lines);
        }
    } else {
        cleanup_tmp();
    }
    clear_lines(&lines);
    free(lines.v);
    for (i = 0; i < (int)nspecs; i++) free(key_specs[i]);
    free(key_specs);
    free(keys);
    return status;
}
