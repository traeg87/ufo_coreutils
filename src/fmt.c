#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct word {
    char *s;
    size_t len;
    char *gap;
    size_t glen;
    unsigned int paren:1, period:1, punct:1, final:1;
};

typedef long long COST;
#define EQUIV(n) ((COST)(n) * (COST)(n))
#define LINE_COST EQUIV(70)
#define SENTENCE_BONUS EQUIV(50)
#define NOBREAK_COST EQUIV(600)
#define PAREN_BONUS EQUIV(40)
#define PUNCT_BONUS EQUIV(40)
#define WIDOW_COST(n) (EQUIV(200) / ((COST)(n) + 2))
#define ORPHAN_COST(n) (EQUIV(150) / ((COST)(n) + 2))

static COST short_cost(long long n)
{
    COST x = (COST)n * 10;
    return x * x;
}

static COST ragged_cost(long long n)
{
    return short_cost(n) / 2;
}

struct paragraph {
    struct word *w;
    size_t n, cap;
    char *indent;      /* first output line indent */
    size_t ilen, iwidth;
    char *cont_indent; /* continuation line indent */
    size_t clen, cwidth;
    int input_lines;
};

static size_t advance_width(size_t col, const char *s, size_t n)
{
    size_t k;
    for (k = 0; k < n; k++) {
        if (s[k] == '\t') col = (col / 8 + 1) * 8;
        else col++;
    }
    return col;
}

struct fmt_opts {
    int uniform;
    int crown;
    int tagged;
};

static char *dup_spaces(size_t n)
{
    char *p = cu_xmalloc(n + 1);
    memset(p, ' ', n);
    p[n] = '\0';
    return p;
}

static char *dup_mem(const char *s, size_t n)
{
    char *p = cu_xmalloc(n + 1);
    if (n) memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static void check_punctuation(struct word *w)
{
    static const char open_chars[] = "(['`\"";
    static const char close_chars[] = ")]'\"";
    size_t finish = w->len - 1;
    w->paren = w->len > 0 && strchr(open_chars, w->s[0]) != NULL;
    w->punct = w->len > 0 && ispunct((unsigned char)w->s[w->len - 1]);
    while (finish > 0 && strchr(close_chars, w->s[finish]) != NULL) finish--;
    w->period = w->len > 0 && strchr(".?!", w->s[finish]) != NULL;
    w->final = 0;
}

static COST base_cost(const struct word *w, size_t start)
{
    COST cost = LINE_COST;
    if (start > 0) {
        const struct word *prev = &w[start - 1];
        if (prev->period) {
            if (prev->final) cost -= SENTENCE_BONUS;
            else cost += NOBREAK_COST;
        } else if (prev->punct) {
            cost -= PUNCT_BONUS;
        } else if (start > 1 && w[start - 2].final) {
            cost += WIDOW_COST(prev->len);
        }
    }
    if (w[start].paren) cost -= PAREN_BONUS;
    else if (w[start].final) cost += ORPHAN_COST(w[start].len);
    return cost;
}

static void free_para(struct paragraph *p)
{
    size_t i;
    for (i = 0; i < p->n; i++) {
        free(p->w[i].s);
        free(p->w[i].gap);
    }
    free(p->w);
    p->w = NULL;
    p->n = p->cap = 0;
    free(p->indent);
    free(p->cont_indent);
    p->indent = p->cont_indent = NULL;
    p->ilen = p->clen = 0;
    p->iwidth = p->cwidth = 0;
    p->input_lines = 0;
}

static void put_indent(const char *s, size_t n)
{
    if (n) fwrite(s, 1, n, stdout);
}

static size_t indent_width(const char *s, size_t n)
{
    return advance_width(0, s, n);
}

/* Choose line breaks with the GNU fmt backward dynamic program. Each
   line pays LINE_COST plus SHORT_COST for its distance from the goal;
   a non-last line also pays RAGGED_COST against the next line. Sentence
   end, punctuation, widow, and orphan adjustments are in base_cost().
   Ties keep the first candidate, which is the shorter earlier line. */
static void flush_para(struct paragraph *p, int width, int goal, int uniform, int first_only)
{
    size_t i, j, n = p->n;
    COST *best_cost;
    long long *line_length;
    size_t *next_break;
    (void)uniform;
    (void)first_only;
    if (n == 0) { free_para(p); return; }
    p->w[n - 1].period = 1;
    p->w[n - 1].final = 1;
    {
        size_t total = p->iwidth, k;
        for (k = 0; k < n; k++) {
            if (k > 0) total = advance_width(total, p->w[k].gap, p->w[k].glen);
            total = advance_width(total, p->w[k].s, p->w[k].len);
        }
        if (width > 0 && total <= (size_t)width) {
            put_indent(p->indent, p->ilen);
            for (k = 0; k < n; k++) {
                if (k > 0) put_indent(p->w[k].gap, p->w[k].glen);
                fwrite(p->w[k].s, 1, p->w[k].len, stdout);
            }
            putchar('\n');
            free_para(p);
            return;
        }
    }
    best_cost = cu_xmalloc((n + 1) * sizeof *best_cost);
    line_length = cu_xmalloc((n + 1) * sizeof *line_length);
    next_break = cu_xmalloc((n + 1) * sizeof *next_break);
    best_cost[n] = 0;
    line_length[n] = 0;
    next_break[n] = n;
    for (i = n; i-- > 0;) {
        COST best = LLONG_MAX / 4;
        size_t best_next = n;
        long long best_len = 0;
        long long base = (i == 0) ? (long long)p->iwidth : (long long)p->cwidth;
        size_t col = (size_t)base;
        long long len;
        size_t wnext = i;
        col = advance_width(col, p->w[i].s, p->w[i].len);
        len = (long long)col;
        for (;;) {
            COST lc;
            wnext++;
            if (wnext == n) {
                lc = 0;
            } else {
                lc = short_cost((long long)goal - len);
                if (next_break[wnext] != n)
                    lc += ragged_cost(len - line_length[wnext]);
            }
            {
                COST wcost = lc + best_cost[wnext];
                if (wcost < best) {
                    best = wcost;
                    best_next = wnext;
                    best_len = len;
                }
            }
            if (wnext == n) break;
            col = advance_width(col, p->w[wnext].gap, p->w[wnext].glen);
            col = advance_width(col, p->w[wnext].s, p->w[wnext].len);
            len = (long long)col;
            if (len > (long long)width) break;
        }
        best_cost[i] = best + base_cost(p->w, i);
        next_break[i] = best_next;
        line_length[i] = best_len;
    }
    i = 0;
    while (i < n) {
        size_t end = next_break[i];
        if (i == 0) put_indent(p->indent, p->ilen);
        else put_indent(p->cont_indent, p->clen);
        for (j = i; j < end; j++) {
            if (j > i) put_indent(p->w[j].gap, p->w[j].glen);
            fwrite(p->w[j].s, 1, p->w[j].len, stdout);
        }
        putchar('\n');
        i = end;
    }
    free(best_cost);
    free(line_length);
    free(next_break);
    free_para(p);
}

static void add_word(struct paragraph *p, const char *s, size_t len,
                     const char *rawgap, size_t rawlen, int across,
                     const struct fmt_opts *o)
{
    struct word *w;
    if (p->n == p->cap) {
        p->cap = p->cap ? p->cap * 2 : 16;
        p->w = cu_xrealloc(p->w, p->cap * sizeof *p->w);
    }
    w = &p->w[p->n];
    w->s = cu_xstrndup(s, len);
    w->len = len;
    w->gap = NULL;
    w->glen = 0;
    check_punctuation(w);
    if (p->n > 0) {
        struct word *prev = &p->w[p->n - 1];
        if (across) {
            size_t gl = prev->final ? 2 : 1;
            w->gap = dup_spaces(gl);
            w->glen = gl;
        } else {
            prev->final = prev->period && rawlen > 1;
            if (o->uniform) {
                size_t gl = prev->final ? 2 : 1;
                w->gap = dup_spaces(gl);
                w->glen = gl;
            } else {
                size_t gl = rawlen ? rawlen : 1;
                w->gap = rawlen ? dup_mem(rawgap, rawlen) : dup_spaces(1);
                w->glen = gl;
            }
        }
    }
    p->n++;
}

static void set_first_indent(struct paragraph *p, const char *ind, size_t ilen)
{
    free(p->indent);
    free(p->cont_indent);
    p->indent = dup_mem(ind, ilen);
    p->ilen = ilen;
    p->iwidth = indent_width(ind, ilen);
    p->cont_indent = dup_mem(ind, ilen);
    p->clen = ilen;
    p->cwidth = p->iwidth;
    p->input_lines = 1;
}

static void set_tagged_indent(struct paragraph *p, const char *ind, size_t ilen)
{
    free(p->indent);
    free(p->cont_indent);
    p->indent = dup_mem(ind, ilen);
    p->ilen = ilen;
    p->iwidth = indent_width(ind, ilen);
    p->cont_indent = cu_xstrdup("");
    p->clen = 0;
    p->cwidth = 0;
    p->input_lines = 1;
}

static void set_cont_indent(struct paragraph *p, const char *ind, size_t ilen)
{
    free(p->cont_indent);
    p->cont_indent = dup_mem(ind, ilen);
    p->clen = ilen;
    p->cwidth = indent_width(ind, ilen);
    p->input_lines = 2;
}

static int indent_eq(const char *a, size_t alen, const char *b, size_t blen)
{
    return alen == blen && (alen == 0 || memcmp(a, b, alen) == 0);
}

static void add_line_words(struct paragraph *p, const char *line, size_t start,
                           size_t len, const struct fmt_opts *o, int split_only,
                           int eol)
{
    size_t ws = start, prev_we = 0, first_index = p->n;
    int first = 1;
    if (split_only) first = 1;
    while (ws < len) {
        size_t we;
        while (ws < len && (line[ws] == ' ' || line[ws] == '\t')) ws++;
        we = ws;
        while (we < len && line[we] != ' ' && line[we] != '\t') we++;
        if (we > ws) {
            if (first) {
                add_word(p, line + ws, we - ws, NULL, 0, p->n > 0 && !split_only, o);
                first = 0;
            } else {
                add_word(p, line + ws, we - ws, line + prev_we, ws - prev_we, 0, o);
            }
            prev_we = we;
        }
        ws = we;
    }
    if (p->n > first_index) {
        struct word *last = &p->w[p->n - 1];
        last->final = eol ? (last->period ? 1u : 0u) : 1u;
    }
}

static int format_stream(FILE *fp, int width, int goal, int split_only,
                         const char *prefix, size_t plen, const struct fmt_opts *o)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    struct paragraph p;

    memset(&p, 0, sizeof p);
    while ((n = getline(&line, &cap, fp)) >= 0) {
        size_t len = (size_t)n, pos = 0, content;
        char *indent;
        size_t ilen;
        int had_newline = 0;
        if (len > 0 && line[len - 1] == '\n') { len--; had_newline = 1; }
        while (pos < len && (line[pos] == ' ' || line[pos] == '\t')) pos++;
        if (pos == len) {
            flush_para(&p, width, goal, o->uniform, 0);
            putchar('\n');
            continue;
        }
        if (prefix) {
            if (!(len - pos >= plen && memcmp(line + pos, prefix, plen) == 0)) {
                flush_para(&p, width, goal, o->uniform, 0);
                fwrite(line, 1, len, stdout);
                putchar('\n');
                continue;
            }
            ilen = pos + plen;
            indent = cu_xmalloc(ilen + 1);
            if (pos) memcpy(indent, line, pos);
            if (plen) memcpy(indent + pos, prefix, plen);
            indent[ilen] = '\0';
            content = pos + plen;
        } else {
            ilen = pos;
            indent = dup_mem(line, pos);
            content = pos;
        }
        if (split_only) {
            struct paragraph q;
            memset(&q, 0, sizeof q);
            set_first_indent(&q, indent, ilen);
            add_line_words(&q, line, content, len, o, 1, had_newline);
            flush_para(&q, width, goal, o->uniform, 1);
            free(indent);
            continue;
        }
        if (p.n == 0) {
            if (o->tagged) set_tagged_indent(&p, indent, ilen);
            else set_first_indent(&p, indent, ilen);
        } else if (o->crown) {
            if (p.input_lines == 1) {
                set_cont_indent(&p, indent, ilen);
            } else if (!indent_eq(indent, ilen, p.cont_indent, p.clen)) {
                flush_para(&p, width, goal, o->uniform, 0);
                set_first_indent(&p, indent, ilen);
            }
        } else if (o->tagged) {
            if (p.input_lines == 1) {
                if (indent_eq(indent, ilen, p.indent, p.ilen)) {
                    flush_para(&p, width, goal, o->uniform, 0);
                    set_tagged_indent(&p, indent, ilen);
                } else {
                    set_cont_indent(&p, indent, ilen);
                }
            } else if (!indent_eq(indent, ilen, p.cont_indent, p.clen)) {
                flush_para(&p, width, goal, o->uniform, 0);
                set_tagged_indent(&p, indent, ilen);
            }
        } else if (!indent_eq(indent, ilen, p.indent, p.ilen)) {
            flush_para(&p, width, goal, o->uniform, 0);
            set_first_indent(&p, indent, ilen);
        }
        add_line_words(&p, line, content, len, o, 0, had_newline);
        free(indent);
    }
    flush_para(&p, width, goal, o->uniform, 0);
    free_para(&p);
    free(line);
    return ferror(fp) ? -1 : 0;
}

int main(int argc, char **argv)
{
    int opt, width = 75, goal = 0, split_only = 0, status = 0, i;
    int width_set = 0;
    const char *prefix = NULL;
    size_t plen = 0;
    struct fmt_opts o;

    memset(&o, 0, sizeof o);
    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "w:g:sup:ctu")) != -1) {
        switch (opt) {
        case 'w':
            width = atoi(optarg);
            width_set = 1;
            if (width < 0) { cu_error(2, 0, "invalid width '%s'", optarg); return 2; }
            break;
        case 'g':
            goal = atoi(optarg);
            if (goal <= 0) { cu_error(2, 0, "invalid width '%s'", optarg); return 2; }
            break;
        case 's': split_only = 1; break;
        case 'p': prefix = optarg; plen = strlen(prefix); break;
        case 'c': o.crown = 1; break;
        case 't': o.tagged = 1; break;
        case 'u': o.uniform = 1; break;
        default: return 2;
        }
    }
    if (goal == 0) {
        if (width > 0) {
            goal = (int)((long long)width * 14 / 15);
            if (goal < 1) goal = 1;
        }
    } else if (!width_set) {
        width = goal + 10;
    }
    if (goal > width) { cu_error(2, 0, "invalid width '%d'", goal); return 2; }
    if (optind == argc) {
        if (format_stream(stdin, width, goal, split_only, prefix, plen, &o) != 0) {
            cu_error(0, errno, "read error");
            status = 1;
        }
    } else {
        for (i = optind; i < argc; i++) {
            FILE *fp = fopen(argv[i], "r");
            if (!fp) { cu_error(0, errno, "%s", argv[i]); status = 1; continue; }
            if (format_stream(fp, width, goal, split_only, prefix, plen, &o) != 0) {
                cu_error(0, errno, "%s: read error", argv[i]);
                status = 1;
            }
            fclose(fp);
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
