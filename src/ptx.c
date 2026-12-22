#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <regex.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct word {
    char *text;
    char *left;
    char *right;
    const char *file;
    int line;
    size_t idx;
    char *ref;
};

struct pword {
    size_t start, end;
    const char *file;
    int line;
    char *ref;
};

struct rec {
    char *key;
    char *left;
    char *right;
    const char *file;
    size_t idx;
    int ref;
    const char *refstr;
};

static int opt_fold;
static int opt_gap = 3;
static int opt_width = 72;
static int opt_auto_ref;
static int opt_refs;
static int opt_right_refs;
static int opt_format; /* 0 text, 1 roff, 2 tex */
static int opt_format_set;
static int opt_traditional;
static const char *opt_flag = "/";
static char *flag_alloc;
static const char *opt_macro = "xx";
static char **only_words;
static size_t n_only;
static char **ignore_words;
static size_t n_ignore;
static int opt_S_set, opt_W_set, opt_b_set;
static char *s_pattern, *w_pattern;
static regex_t s_re, w_re;
static int s_re_ok, w_re_ok;
static unsigned char break_set[256];

static struct word *g_words;
static size_t g_nwords, g_capwords;
static struct pword *g_pwords;
static size_t g_npwords, g_cap_pwords;
static char *g_sbuf;
static size_t g_slen, g_scap;
static size_t g_next_idx;

static int cmp_rec(const void *a, const void *b)
{
    const struct rec *x = a, *y = b;
    int c;
    if (opt_fold) {
        const unsigned char *p = (const unsigned char *)x->key;
        const unsigned char *q = (const unsigned char *)y->key;
        while (*p && *q) {
            int pc = tolower(*p), qc = tolower(*q);
            if (pc != qc) { c = pc - qc; goto done; }
            p++; q++;
        }
        c = (int)*p - (int)*q;
    } else {
        c = strcmp(x->key, y->key);
    }
done:
    if (c != 0) return c;
    return x->idx < y->idx ? -1 : x->idx > y->idx ? 1 : 0;
}

static void flush_prefix(size_t split)
{
    size_t k, keep = 0;
    if (split > g_slen) split = g_slen;
    for (k = 0; k < g_npwords; k++) {
        struct pword *pw = &g_pwords[k];
        if (pw->end <= split) {
            size_t le = pw->start, re = split;
            size_t ll, rl;
            struct word *w;
            while (le > 0 && g_sbuf[le - 1] == ' ') le--;
            while (re > pw->end && g_sbuf[re - 1] == ' ') re--;
            ll = le;
            rl = re - pw->end;
            if (g_nwords == g_capwords) {
                g_capwords = g_capwords ? g_capwords * 2 : 64;
                g_words = cu_xrealloc(g_words, g_capwords * sizeof *g_words);
            }
            w = &g_words[g_nwords];
            w->text = cu_xmalloc(pw->end - pw->start + 1);
            memcpy(w->text, g_sbuf + pw->start, pw->end - pw->start);
            w->text[pw->end - pw->start] = '\0';
            w->left = cu_xmalloc(ll + 1);
            memcpy(w->left, g_sbuf, ll);
            w->left[ll] = '\0';
            w->right = cu_xmalloc(rl + 1);
            memcpy(w->right, g_sbuf + pw->end, rl);
            w->right[rl] = '\0';
            w->file = pw->file;
            w->line = pw->line;
            w->idx = g_next_idx++;
            w->ref = pw->ref;
            pw->ref = NULL;
            g_nwords++;
        } else {
            struct pword np = *pw;
            if (np.start < split) np.start = split;
            np.start -= split;
            np.end -= split;
            g_pwords[keep++] = np;
        }
    }
    g_npwords = keep;
    if (split <= g_slen) {
        memmove(g_sbuf, g_sbuf + split, g_slen - split);
        g_slen -= split;
        g_sbuf[g_slen] = '\0';
    }
}

static void flush_sentence(void)
{
    flush_prefix(g_slen);
}

static void add_pword(size_t start, size_t end, const char *file, int line,
                      const char *ref)
{
    if (g_npwords == g_cap_pwords) {
        g_cap_pwords = g_cap_pwords ? g_cap_pwords * 2 : 64;
        g_pwords = cu_xrealloc(g_pwords, g_cap_pwords * sizeof *g_pwords);
    }
    g_pwords[g_npwords].start = start;
    g_pwords[g_npwords].end = end;
    g_pwords[g_npwords].file = file;
    g_pwords[g_npwords].line = line;
    g_pwords[g_npwords].ref = ref ? cu_xstrdup(ref) : NULL;
    g_npwords++;
}

static void append_sentence_text(const char *text, const char *file, int line,
                                 const char *ref)
{
    size_t len = strlen(text), i;
    char *norm;
    size_t base;
    if (len == 0) return;
    norm = cu_xmalloc(len + 1);
    for (i = 0; i < len; i++)
        norm[i] = isspace((unsigned char)text[i]) ? ' ' : text[i];
    norm[len] = '\0';
    if (g_slen + len + 2 > g_scap) {
        g_scap = (g_slen + len + 2) * 2;
        g_sbuf = cu_xrealloc(g_sbuf, g_scap);
    }
    base = g_slen;
    memcpy(g_sbuf + base, norm, len);
    g_slen += len;
    g_sbuf[g_slen] = '\0';
    if (opt_W_set && w_pattern && w_pattern[0]) {
        size_t off = 0;
        while (off <= len) {
            regmatch_t pm;
            if (regexec(&w_re, norm + off, 1, &pm, 0) != 0) break;
            {
                size_t s = off + (size_t)pm.rm_so;
                size_t e = off + (size_t)pm.rm_eo;
                if (e == s) {
                    if (off + s >= len) break;
                    off = s + 1;
                    continue;
                }
                add_pword(base + s, base + e, file, line, ref);
                off = e;
            }
        }
    } else if (opt_b_set && !(opt_W_set && w_pattern && w_pattern[0])) {
        for (i = 0; i < len; ) {
            size_t j, run_end, q;
            int nonspace = 0;
            if (break_set[(unsigned char)norm[i]]) { i++; continue; }
            j = i + 1;
            while (j < len && !break_set[(unsigned char)norm[j]]) j++;
            run_end = j;
            while (j > i && norm[j - 1] == ' ') j--;
            for (q = i; q < j; q++)
                if (!isspace((unsigned char)norm[q])) { nonspace = 1; break; }
            if (nonspace) add_pword(base + i, base + j, file, line, ref);
            i = run_end;
        }
    } else {
        for (i = 0; i < len; ) {
            size_t j;
            if (opt_traditional) {
                if (norm[i] == ' ') { i++; continue; }
                j = i + 1;
                while (j < len && norm[j] != ' ') j++;
            } else {
                if (!((norm[i] >= 'A' && norm[i] <= 'Z') || (norm[i] >= 'a' && norm[i] <= 'z'))) {
                    i++;
                    continue;
                }
                j = i + 1;
                while (j < len && ((norm[j] >= 'A' && norm[j] <= 'Z') ||
                                   (norm[j] >= 'a' && norm[j] <= 'z'))) j++;
            }
            add_pword(base + i, base + j, file, line, ref);
            i = j;
        }
    }
    free(norm);
}

static int line_ends_sentence(const char *raw)
{
    size_t n = strlen(raw);
    while (n > 0 && isspace((unsigned char)raw[n - 1])) n--;
    while (n > 0 && (raw[n - 1] == '"' || raw[n - 1] == '\'' || raw[n - 1] == ')' ||
                     raw[n - 1] == ']' || raw[n - 1] == '}')) n--;
    if (n == 0) return 0;
    return raw[n - 1] == '.' || raw[n - 1] == '!' || raw[n - 1] == '?';
}

static char *unescape_opt(const char *s)
{
    char *out = cu_xmalloc(strlen(s) + 1);
    char *d = out;
    while (*s) {
        if (*s != '\\') { *d++ = *s++; continue; }
        s++;
        switch (*s) {
        case 'a': *d++ = '\a'; s++; break;
        case 'b': *d++ = '\b'; s++; break;
        case 'f': *d++ = '\f'; s++; break;
        case 'n': *d++ = '\n'; s++; break;
        case 'r': *d++ = '\r'; s++; break;
        case 't': *d++ = '\t'; s++; break;
        case 'v': *d++ = '\v'; s++; break;
        case '\\': *d++ = '\\'; s++; break;
        case '"': *d++ = '"'; s++; break;
        case 'x': {
            int v = 0, n = 0;
            s++;
            while (n < 2) {
                int c = (unsigned char)*s, h;
                if (c >= '0' && c <= '9') h = c - '0';
                else if (c >= 'a' && c <= 'f') h = c - 'a' + 10;
                else if (c >= 'A' && c <= 'F') h = c - 'A' + 10;
                else break;
                v = v * 16 + h; s++; n++;
            }
            if (n == 0) *d++ = 'x';
            else *d++ = (char)v;
            break;
        }
        default:
            if (*s >= '0' && *s <= '7') {
                int v = 0, n = 0;
                while (n < 3 && *s >= '0' && *s <= '7') {
                    v = v * 8 + (*s - '0'); s++; n++;
                }
                *d++ = (char)v;
            } else if (*s) {
                *d++ = '\\';
                *d++ = *s++;
            } else {
                *d++ = '\\';
            }
            break;
        }
    }
    *d = '\0';
    return out;
}

static int in_list(char **list, size_t n, const char *word)
{
    size_t i;
    for (i = 0; i < n; i++)
        if (strcmp(list[i], word) == 0) return 1;
    return 0;
}

static int load_break_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    int c;
    if (!fp) {
        cu_error(1, errno, "%s", path);
        return -1;
    }
    while ((c = fgetc(fp)) != EOF) break_set[(unsigned char)c] = 1;
    if (ferror(fp)) {
        cu_error(1, errno, "%s: read error", path);
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return 0;
}

static int load_list(const char *path, char ***arr, size_t *n)
{
    FILE *fp = fopen(path, "r");
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    if (!fp) {
        cu_error(0, errno, "%s", path);
        return -1;
    }
    while ((len = getline(&line, &cap, fp)) >= 0) {
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
        if (len == 0) continue;
        *arr = cu_xrealloc(*arr, (*n + 1) * sizeof **arr);
        (*arr)[(*n)++] = cu_xstrdup(line);
    }
    free(line);
    if (ferror(fp)) {
        cu_error(0, errno, "%s: read error", path);
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return 0;
}

static void process_line(char *line, const char *file, int *line_no)
{
    int curline = ++(*line_no);
    if (opt_refs) {
        char *p = line, *rstart;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p) {
            rstart = p;
            while (*p && !isspace((unsigned char)*p)) p++;
            if (*p) *p++ = '\0';
            append_sentence_text(p, file, curline, rstart);
        }
        flush_sentence();
    } else {
        append_sentence_text(line, file, curline, NULL);
        if (opt_S_set) {
            if (s_pattern && s_pattern[0]) {
                for (;;) {
                    regmatch_t pm;
                    if (regexec(&s_re, g_sbuf, 1, &pm, 0) != 0) break;
                    if (pm.rm_eo <= 0) break;
                    flush_prefix((size_t)pm.rm_eo);
                }
            }
        } else if (line_ends_sentence(line)) {
            flush_sentence();
        }
    }
}

static const char *record_ref(const struct rec *r, int text, char *buf, size_t sz)
{
    if (opt_auto_ref) {
        if (r->file && r->file[0])
            snprintf(buf, sz, "%s:%d%s", r->file, r->ref, text ? ":" : "");
        else
            snprintf(buf, sz, ":%d%s", r->ref, text ? ":" : "");
        return buf;
    }
    if (opt_refs && r->refstr) return r->refstr;
    return NULL;
}

static void print_quoted(const char *s)
{
    putchar('"');
    for (; *s; s++) {
        if (*s == '"') putchar('"');
        putchar(*s);
    }
    putchar('"');
}

struct tok { size_t s, e; };
struct layout {
    char *tail;
    char *before;
    char *keyafter;
    char *after;
    char *head;
    int before_flag_only;
};

static struct tok *split_tokens(const char *s, size_t *n_out)
{
    struct tok *v = NULL;
    size_t n = 0, cap = 0, i = 0;
    while (s[i]) {
        size_t st;
        while (s[i] == ' ') i++;
        if (!s[i]) break;
        st = i;
        while (s[i] && s[i] != ' ') i++;
        if (n == cap) {
            cap = cap ? cap * 2 : 16;
            v = cu_xrealloc(v, cap * sizeof *v);
        }
        v[n].s = st;
        v[n].e = i;
        n++;
    }
    *n_out = n;
    return v;
}

static char *slice_dup(const char *s, struct tok *t, size_t from, size_t to)
{
    size_t len = t[to].e - t[from].s;
    char *out = cu_xmalloc(len + 1);
    memcpy(out, s + t[from].s, len);
    out[len] = '\0';
    return out;
}

static char *join_flag(const char *text, int front)
{
    size_t fl = strlen(opt_flag), tl = strlen(text);
    char *out = cu_xmalloc(fl + tl + 1);
    if (front) {
        memcpy(out, opt_flag, fl);
        memcpy(out + fl, text, tl + 1);
    } else {
        memcpy(out, text, tl);
        memcpy(out + tl, opt_flag, fl + 1);
    }
    return out;
}

static void compute_layout(const struct rec *r, int L, struct layout *ly)
{
    int gap = opt_gap;
    int F = (int)strlen(opt_flag);
    int Fw = opt_traditional ? 0 : F;
    int Bu = L - gap - (Fw ? 2 * Fw : 0);
    int Bf = L - gap - Fw;
    int A = F ? L - 2 * F : L;
    int K = L + gap;
    size_t kwlen = strlen(r->key);
    struct tok *lt = NULL, *rt = NULL;
    size_t nl = 0, nr = 0, chosen = 0, rest = 0, accepted = 0;
    size_t i;

    if (Bu < 0) Bu = 0;
    if (Bf < 0) Bf = 0;
    if (A < 0) A = 0;
    ly->tail = cu_xstrdup("");
    ly->before = cu_xstrdup("");
    ly->keyafter = cu_xstrdup(r->key);
    ly->after = cu_xstrdup(r->right);
    ly->head = cu_xstrdup("");
    ly->before_flag_only = 0;

    /* Left context: fit the longest word-boundary suffix in the before field. */
    lt = split_tokens(r->left, &nl);
    if (nl > 0) {
        for (i = 0; i < nl; i++) {
            size_t len = lt[nl - 1].e - lt[i].s;
            if (len <= (size_t)Bu) {
                chosen = nl - i;
                break;
            }
        }
        if (chosen == nl && strlen(r->left) <= (size_t)Bu) {
            free(ly->before);
            ly->before = cu_xstrdup(r->left);
        } else if (chosen > 0) {
            free(ly->before);
            ly->before = slice_dup(r->left, lt, nl - chosen, nl - 1);
        }
    }
    rest = nl - chosen;

    /* Right context: keep words that fit in the keyword/after field. */
    rt = split_tokens(r->right, &nr);
    if (nr == 0) {
        free(ly->keyafter);
        ly->keyafter = cu_xmalloc(kwlen + strlen(r->right) + 1);
        memcpy(ly->keyafter, r->key, kwlen);
        strcpy(ly->keyafter + kwlen, r->right);
    } else {
        for (i = 0; i < nr; i++) {
            size_t len = kwlen + rt[i].e;
            if (opt_traditional ? len < (size_t)A : len <= (size_t)A) accepted = i + 1;
            else break;
        }
        if (accepted == nr) {
            free(ly->keyafter);
            ly->keyafter = cu_xmalloc(kwlen + strlen(r->right) + 1);
            memcpy(ly->keyafter, r->key, kwlen);
            strcpy(ly->keyafter + kwlen, r->right);
        } else if (accepted > 0) {
            size_t plen = rt[accepted - 1].e;
            free(ly->keyafter);
            ly->keyafter = cu_xmalloc(kwlen + plen + 1);
            memcpy(ly->keyafter, r->key, kwlen);
            memcpy(ly->keyafter + kwlen, r->right, plen);
            ly->keyafter[kwlen + plen] = '\0';
        } else {
            free(ly->keyafter);
            ly->keyafter = cu_xstrdup(r->key);
        }
        if (accepted < nr) {
            int tmax_i = L - 2 * gap - (int)strlen(ly->before) - (Fw ? Fw + 1 : 0);
            size_t tmax = tmax_i > 0 ? (size_t)tmax_i : 0;
            size_t ovlen = rt[nr - 1].e - rt[accepted].s;
            int full_ok = Fw == 0 ? (ovlen < tmax) :
                          (ovlen + (size_t)Fw <= tmax);
            if (tmax > 0 && full_ok) {
                free(ly->tail);
                ly->tail = slice_dup(r->right, rt, accepted, nr - 1);
            } else if (tmax > 0) {
                size_t best = accepted;
                int found = 0;
                for (i = accepted; i < nr; i++) {
                    size_t plen = rt[i].e - rt[accepted].s;
                    int ok;
                    if (Fw == 0) ok = plen < tmax;
                    else ok = (plen + (size_t)Fw <= tmax);
                    if (ok) { best = i + 1; found = 1; }
                    else break;
                }
                if (found) {
                    char *part = slice_dup(r->right, rt, accepted, best - 1);
                    free(ly->tail);
                    ly->tail = join_flag(part, 0);
                    free(part);
                }
            }
            if (ly->tail[0] == '\0') {
                char *ka = join_flag(ly->keyafter, 0);
                free(ly->keyafter);
                ly->keyafter = ka;
            }
        }
    }
    if (accepted == nr) {
        /* no right overflow: after is the original right context */
    } else {
        free(ly->after);
        ly->after = cu_xstrdup(ly->keyafter + kwlen);
    }

    /* Right overflow uses the tail field; otherwise wrap left overflow to head. */
    if (rest > 0 && ly->tail[0] == '\0') {
        size_t rstart = lt[0].s;
        size_t rend = lt[rest - 1].e;
        size_t rlen = rend - rstart;
        int right_end = K + (int)strlen(ly->keyafter);
        int avail = (K + L) - right_end - gap;
        size_t hchosen = 0;
        if (F == 0) {
            int Hkw = L - (int)kwlen - 2 * gap;
            int comp = rlen < (size_t)(Hkw > 0 ? Hkw : 0) ||
                       (nr > 0 && rlen <= (size_t)(avail > 0 ? avail : 0));
            if (comp && rlen <= (size_t)(avail > 0 ? avail : 0)) {
                free(ly->head);
                ly->head = slice_dup(r->left, lt, 0, rest - 1);
            } else {
                size_t wlen = lt[rest - 1].e - lt[rest - 1].s;
                int hcap = Hkw;
                if (hcap > avail) hcap = avail;
                for (i = 1; rest >= 2 && i <= rest - 2; i++) {
                    size_t slen = lt[rest - 1].e - lt[i].s;
                    if (slen < (size_t)(hcap > 0 ? hcap : 0)) {
                        char *part = slice_dup(r->left, lt, i, rest - 1);
                        free(ly->head);
                        if (F > 0) { ly->head = join_flag(part, 1); free(part); }
                        else ly->head = part;
                        hchosen = 1;
                        break;
                    }
                }
                if (!hchosen && avail > 0 &&
                    (opt_traditional ? wlen < (size_t)avail : wlen <= (size_t)avail)) {
                    char *part = slice_dup(r->left, lt, rest - 1, rest - 1);
                    free(ly->head);
                    if (F > 0) { ly->head = join_flag(part, 1); free(part); }
                    else ly->head = part;
                }
            }
        } else {
            int Hkw = L - (int)kwlen - gap - F;
            int cap_complete = avail - 2 * F - (opt_traditional && nr == 0 ? 2 : 0);
            int cap_suffix = avail - F;
            int H = Hkw;
            if (cap_suffix < H) H = cap_suffix;
            if (H < 0) H = 0;
            if (rlen < (size_t)(Hkw > 0 ? Hkw : 0) &&
                rlen <= (size_t)(cap_complete > 0 ? cap_complete : 0)) {
                free(ly->head);
                ly->head = slice_dup(r->left, lt, 0, rest - 1);
            } else {
                for (i = 1; i < rest; i++) {
                    size_t len = lt[rest - 1].e - lt[i].s + (size_t)F;
                    int ok = opt_traditional ? len < (size_t)H : len <= (size_t)H;
                    if (ok) { hchosen = rest - i; break; }
                }
                if (hchosen > 0) {
                    char *part = slice_dup(r->left, lt, rest - hchosen, rest - 1);
                    free(ly->head);
                    ly->head = join_flag(part, 1);
                    free(part);
                }
            }
        }
    }
    if (rest > 0 && ly->head[0] == '\0') {
        /* Fall back to a flagged suffix in the before field. */
        size_t bchosen = 0;
        for (i = 0; i < nl; i++) {
            size_t wlen = lt[nl - 1].e - lt[i].s;
            size_t len = opt_traditional ? wlen : wlen + (size_t)F;
            if (len <= (size_t)Bf) {
                bchosen = nl - i;
                break;
            }
        }
        if (bchosen > 0) {
            char *part = slice_dup(r->left, lt, nl - bchosen, nl - 1);
            free(ly->before);
            ly->before = join_flag(part, 1);
            free(part);
        } else if (F > 0) {
            free(ly->before);
            ly->before = cu_xstrdup(opt_flag);
            ly->before_flag_only = 1;
        } else if (F == 0 && ly->before[0] == '\0') {
            ly->before_flag_only = 1;
        } else if (ly->tail[0] != '\0') {
            free(ly->before);
            ly->before = cu_xstrdup("");
        }
    }
    free(lt);
    free(rt);
}

static void free_layout(struct layout *ly)
{
    free(ly->tail);
    free(ly->before);
    free(ly->keyafter);
    free(ly->after);
    free(ly->head);
}

static void print_roff(const struct rec *r, const struct layout *ly)
{
    char rb[1024];
    const char *ref = record_ref(r, 0, rb, sizeof rb);
    const char *p;
    printf(".%s ", opt_macro);
    print_quoted(ly->tail);
    putchar(' ');
    print_quoted(ly->before);
    putchar(' ');
    putchar('"');
    for (p = ly->keyafter; *p; p++) {
        if (*p == '"') putchar('"');
        putchar(*p);
    }
    putchar('"');
    putchar(' ');
    print_quoted(ly->head);
    if (ref) {
        putchar(' ');
        print_quoted(ref);
    }
    putchar('\n');
}

static void print_tex_str(const char *s)
{
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c < 0x20 || c >= 0x7f) { putchar(' '); continue; }
        switch (c) {
        case '$': case '%': case '&': case '#': case '_':
            putchar('\\'); putchar(c); break;
        case '{': fputs("$\\{$", stdout); break;
        case '}': fputs("$\\}$", stdout); break;
        case '\\': fputs("\\backslash{}", stdout); break;
        default: putchar(c); break;
        }
    }
}

static char *strip_front_flag(const char *s)
{
    size_t fl = strlen(opt_flag);
    if (fl && strncmp(s, opt_flag, fl) == 0) return cu_xstrdup(s + fl);
    return cu_xstrdup(s);
}

static char *strip_back_flag(const char *s)
{
    size_t fl = strlen(opt_flag), sl = strlen(s);
    if (fl && sl >= fl && strcmp(s + sl - fl, opt_flag) == 0) {
        char *out = cu_xmalloc(sl - fl + 1);
        memcpy(out, s, sl - fl);
        out[sl - fl] = '\0';
        return out;
    }
    return cu_xstrdup(s);
}

static void print_tex(const struct rec *r, const struct layout *ly)
{
    char rb[1024];
    const char *ref = record_ref(r, 0, rb, sizeof rb);
    char *tail = strip_back_flag(ly->tail);
    char *before = ly->before_flag_only ? cu_xstrdup("") : strip_front_flag(ly->before);
    char *after = strip_back_flag(ly->after);
    char *head = strip_front_flag(ly->head);
    printf("\\%s ", opt_macro);
    putchar('{'); print_tex_str(tail); putchar('}');
    putchar('{'); print_tex_str(before); putchar('}');
    putchar('{'); print_tex_str(r->key); putchar('}');
    putchar('{'); print_tex_str(after); putchar('}');
    putchar('{'); print_tex_str(head); putchar('}');
    if (ref) {
        putchar('{');
        print_tex_str(ref);
        putchar('}');
    }
    putchar('\n');
    free(tail);
    free(before);
    free(after);
    free(head);
}

static void print_record(const struct rec *r)
{
    int L = opt_width / 2;
    int K = L + opt_gap;
    int shift = 0;
    char rb[1024];
    const char *ref;
    size_t R = 0;
    size_t leftlen = strlen(r->left);
    size_t kwlen = strlen(r->key);
    size_t rightlen = strlen(r->right);
    int left_limit, pad, i;
    const char *lstr, *rstr;
    struct layout ly;
    int layout_L;
    char *full_ka;

    ref = record_ref(r, !opt_right_refs, rb, sizeof rb);
    if (ref) R = strlen(ref);
    if (!opt_right_refs) {
        if (ref) {
            if (opt_auto_ref) {
                if (R >= 4) shift = (int)((R - 4) / 2);
                else shift = -(int)((5 - R) / 2);
            } else {
                shift = (int)((R - 1) / 2) - 1;
            }
        }
        L += shift;
        K += shift;
        left_limit = L;
    } else {
        K = L;
        left_limit = K - opt_gap;
        if (left_limit < 0) left_limit = 0;
    }
    layout_L = opt_width / 2;
            if (!opt_right_refs && ref) layout_L += shift;
    if (layout_L < 0) layout_L = 0;
    {
        int auto_left = (opt_auto_ref && !opt_right_refs && ref != NULL);
        if (!opt_right_refs && ref) {
            int lw = layout_L - (int)R + (auto_left ? 1 : 0);
            if (lw < opt_gap) lw = opt_gap;
            if (lw < 0) lw = 0;
            layout_L = lw;
        }
    }
    compute_layout(r, layout_L, &ly);
    if (opt_format == 1) { print_roff(r, &ly); free_layout(&ly); return; }
    if (opt_format == 2) { print_tex(r, &ly); free_layout(&ly); return; }

    full_ka = cu_xmalloc(kwlen + rightlen + 1);
    memcpy(full_ka, r->key, kwlen);
    memcpy(full_ka + kwlen, r->right, rightlen + 1);
    if (ly.tail[0] == '\0' && ly.head[0] == '\0' &&
        strcmp(ly.before, r->left) == 0 && strcmp(ly.keyafter, full_ka) == 0) {
        /* Fast path for unwrapped records (preserves reference alignment). */
        lstr = r->left;
        rstr = r->right;
        pad = left_limit - (int)leftlen;
        if (pad < 0) pad = 0;
        if (!opt_right_refs) {
            if (pad < (int)R) pad = (int)R;
            if (ref) fputs(ref, stdout);
            for (i = (int)R; i < pad; i++) putchar(' ');
        } else {
            for (i = 0; i < pad; i++) putchar(' ');
        }
        fputs(lstr, stdout);
        for (i = 0; i < opt_gap; i++) putchar(' ');
        fputs(r->key, stdout);
        if (rstr[0]) fputs(rstr, stdout);
        if (opt_right_refs && ref) {
            long col = (long)pad + (long)strlen(lstr) + opt_gap +
                       (long)kwlen + (long)rightlen;
            long target = opt_width + opt_gap;
            while (col < target) { putchar(' '); col++; }
            if (col > target) putchar(' ');
            fputs(ref, stdout);
        }
        putchar('\n');
        free(full_ka);
        free_layout(&ly);
        return;
    }
    free(full_ka);

    /* Wrapped layout: left field width L, gap, keyword/after, right-aligned head. */
    {
        int field_start = 0;
        int left_w = layout_L;
        int auto_left = (opt_auto_ref && !opt_right_refs && ref != NULL);
        char *field;
        size_t blen = strlen(ly.before), tlen = strlen(ly.tail);
        if (ref && !opt_right_refs)
            field_start = auto_left ? (int)R - 1 : (int)R;
        if (opt_right_refs) left_w -= opt_gap;
        if (left_w < 0) left_w = 0;
        if (ly.before_flag_only) left_w++;
        field = cu_xmalloc((size_t)left_w + 1);
        memset(field, ' ', (size_t)left_w);
        field[left_w] = '\0';
        if (tlen > 0) {
            size_t off = opt_right_refs ? 0 : (size_t)opt_gap;
            if (off + tlen > (size_t)left_w) memset(field, ' ', (size_t)left_w);
            else memcpy(field + off, ly.tail, tlen);
        }
        if (blen > 0) {
            size_t off = (blen <= (size_t)left_w) ? (size_t)left_w - blen : 0;
            if (blen > (size_t)left_w) blen = (size_t)left_w;
            memcpy(field + off, ly.before, blen);
        }
        if (!opt_right_refs) {
            if (ref) {
                if (auto_left) {
                    fwrite(ref, 1, R - 1, stdout);
                    putchar(':');
                    if (left_w > 1) fputs(field + 1, stdout);
                } else {
                    fputs(ref, stdout);
                    fputs(field, stdout);
                }
            } else {
                fputs(field, stdout);
            }
        } else {
            fputs(field, stdout);
        }
        for (i = 0; i < opt_gap; i++) putchar(' ');
        fputs(ly.keyafter, stdout);
        if (ly.head[0]) {
            long cur = (long)field_start + left_w + opt_gap + (long)strlen(ly.keyafter);
            long hs = opt_right_refs
                    ? (long)opt_width - (long)strlen(ly.head) +
                      ((ly.before_flag_only && (ref == NULL || opt_right_refs)) ? 1 : 0)
                    : (long)field_start + left_w + opt_gap + left_w - (long)strlen(ly.head);
            if (hs < cur + 1) hs = cur + 1;
            while (cur < hs) { putchar(' '); cur++; }
            fputs(ly.head, stdout);
            cur += (long)strlen(ly.head);
            if (opt_right_refs && ref) {
                long target = opt_width + opt_gap + (ly.before_flag_only ? 1 : 0);
                while (cur < target) { putchar(' '); cur++; }
                if (cur > target) putchar(' ');
                fputs(ref, stdout);
            }
        } else if (opt_right_refs && ref) {
            long cur = (long)field_start + left_w + opt_gap + (long)strlen(ly.keyafter);
            long target = opt_width + opt_gap + (ly.before_flag_only ? 1 : 0);
            while (cur < target) { putchar(' '); cur++; }
            if (cur > target) putchar(' ');
            fputs(ref, stdout);
        }
        putchar('\n');
        free(field);
    }
    free_layout(&ly);
}

static int parse_positive(const char *s, int *out, const char *what)
{
    char *ep;
    long v;
    errno = 0;
    v = strtol(s, &ep, 10);
    if (errno || ep == s || *ep != '\0' || v <= 0 || v > 2147483647L) {
        cu_error(1, 0, "invalid %s: '%s'", what, s);
        return -1;
    }
    *out = (int)v;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    struct rec *recs;
    size_t r, nr;
    const char *ignore_file = NULL, *only_file = NULL;
    int arg_start, arg_end;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "AF:GM:O::RS:TW:b:fg:i:o:rtw:")) != -1) {
        switch (opt) {
        case 'A': opt_auto_ref = 1; break;
        case 'F': free(flag_alloc); flag_alloc = unescape_opt(optarg); opt_flag = flag_alloc; break;
        case 'M': opt_macro = optarg; break;
        case 'O':
            opt_format_set = 1;
            if (optarg) {
                if (strcmp(optarg, "roff") == 0) opt_format = 1;
                else if (strcmp(optarg, "tex") == 0) opt_format = 2;
                else {
                    cu_error(1, 0, "invalid argument '%s' for '--format'", optarg);
                    return 1;
                }
            } else {
                opt_format = 1;
            }
            break;
        case 'R': opt_right_refs = 1; break;
        case 'T': opt_format = 2; opt_format_set = 1; break;
        case 'f': opt_fold = 1; break;
        case 'g': if (parse_positive(optarg, &opt_gap, "gap width") != 0) return 1; break;
        case 'i': ignore_file = optarg; break;
        case 'o': only_file = optarg; break;
        case 'r': opt_refs = 1; break;
        case 'S':
            opt_S_set = 1;
            free(s_pattern);
            s_pattern = unescape_opt(optarg);
            break;
        case 'W':
            opt_W_set = 1;
            free(w_pattern);
            w_pattern = unescape_opt(optarg);
            break;
        case 'b':
            opt_b_set = 1;
            if (load_break_file(optarg) != 0) return 1;
            break;
        case 't': opt_width = 100; break;
        case 'w': if (parse_positive(optarg, &opt_width, "line width") != 0) return 1; break;
        case 'G': opt_traditional = 1; break;
        default: return 1;
        }
    }
    if (opt_traditional && !opt_format_set) opt_format = 1;
    if (opt_S_set && s_pattern && s_pattern[0]) {
        regmatch_t pm0;
        if (regcomp(&s_re, s_pattern, REG_EXTENDED) != 0) {
            cu_error(1, 0, "invalid sentence regexp '%s'", s_pattern);
            free(s_pattern);
            return 1;
        }
        if (regexec(&s_re, "", 1, &pm0, 0) == 0 && pm0.rm_so == pm0.rm_eo) {
            cu_error(1, 0, "regular expression has a match of length zero: '%s'", s_pattern);
            regfree(&s_re);
            free(s_pattern);
            return 1;
        }
        s_re_ok = 1;
    }
    if (opt_W_set && w_pattern && w_pattern[0]) {
        if (regcomp(&w_re, w_pattern, REG_EXTENDED) != 0) {
            cu_error(1, 0, "invalid word regexp '%s'", w_pattern);
            free(s_pattern);
            free(w_pattern);
            if (s_re_ok) regfree(&s_re);
            return 1;
        }
        w_re_ok = 1;
    }
    if (ignore_file && load_list(ignore_file, &ignore_words, &n_ignore) != 0) {
        free(ignore_words);
        free(s_pattern);
        free(w_pattern);
        if (s_re_ok) regfree(&s_re);
        if (w_re_ok) regfree(&w_re);
        return 1;
    }
    if (only_file && load_list(only_file, &only_words, &n_only) != 0) {
        free(ignore_words);
        free(only_words);
        return 1;
    }
    arg_start = optind;
    arg_end = argc;
    if (opt_traditional) {
        if (argc - optind > 2) {
            cu_error(1, 0, "extra operand '%s'", argv[optind + 2]);
            return 1;
        }
        if (argc - optind == 2 && strcmp(argv[optind + 1], "-") != 0) {
            if (!freopen(argv[optind + 1], "w", stdout)) {
                cu_error(1, errno, "%s", argv[optind + 1]);
                return 1;
            }
        }
        arg_end = (argc - optind >= 1) ? optind + 1 : optind;
    }
    if (arg_start < arg_end) {
        for (i = arg_start; i < arg_end; i++) {
            FILE *fp;
            char *line = NULL;
            size_t cap = 0;
            ssize_t n;
            int line_no = 0;
            if (strcmp(argv[i], "-") == 0) {
                fp = stdin;
            } else {
                fp = fopen(argv[i], "r");
                if (!fp) {
                    cu_error(1, errno, "%s", argv[i]);
                    status = 1;
                    break;
                }
            }
            while ((n = getline(&line, &cap, fp)) >= 0)
                process_line(line, (fp == stdin) ? NULL : argv[i], &line_no);
            flush_sentence();
            free(line);
            if (fp != stdin) fclose(fp);
        }
    } else {
        char *line = NULL;
        size_t cap = 0;
        ssize_t n;
        int line_no = 0;
        while ((n = getline(&line, &cap, stdin)) >= 0)
            process_line(line, NULL, &line_no);
        flush_sentence();
        free(line);
    }

    recs = cu_xmalloc((g_nwords ? g_nwords : 1) * sizeof *recs);
    nr = 0;
    for (r = 0; r < g_nwords; r++) {
        if (only_words && !in_list(only_words, n_only, g_words[r].text)) continue;
        if (ignore_words && in_list(ignore_words, n_ignore, g_words[r].text)) continue;
        recs[nr].key = g_words[r].text;
        recs[nr].left = g_words[r].left;
        g_words[r].left = NULL;
        recs[nr].right = g_words[r].right;
        g_words[r].right = NULL;
        recs[nr].file = g_words[r].file;
        recs[nr].idx = g_words[r].idx;
        recs[nr].ref = g_words[r].line;
        recs[nr].refstr = g_words[r].ref;
        nr++;
    }
    qsort(recs, nr, sizeof *recs, cmp_rec);
    for (r = 0; r < nr; r++) print_record(&recs[r]);
    for (r = 0; r < nr; r++) {
        free(recs[r].left);
        free(recs[r].right);
    }
    for (r = 0; r < g_nwords; r++) {
        free(g_words[r].text);
        free(g_words[r].left);
        free(g_words[r].right);
        free(g_words[r].ref);
    }
    free(recs);
    free(g_words);
    free(g_pwords);
    free(g_sbuf);
    for (r = 0; r < n_only; r++) free(only_words[r]);
    for (r = 0; r < n_ignore; r++) free(ignore_words[r]);
    free(only_words);
    free(ignore_words);
    free(flag_alloc);
    free(s_pattern);
    free(w_pattern);
    if (s_re_ok) regfree(&s_re);
    if (w_re_ok) regfree(&w_re);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
