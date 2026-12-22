#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

static int parse_count(const char *s, unsigned long long *out)
{
    char *ep;
    unsigned long long v;
    errno = 0;
    v = strtoull(s, &ep, 0);
    if (errno || ep == s) return -1;
    if (strncasecmp(ep, "KiB", 3) == 0) { v *= 1024ULL; ep += 3; }
    else if (strncasecmp(ep, "MiB", 3) == 0) { v *= 1024ULL * 1024ULL; ep += 3; }
    else if (strncasecmp(ep, "GiB", 3) == 0) { v *= 1024ULL * 1024ULL * 1024ULL; ep += 3; }
    else if (*ep == 'k' || *ep == 'K') { v *= 1024ULL; ep++; }
    else if (*ep == 'm' || *ep == 'M') { v *= 1024ULL * 1024ULL; ep++; }
    else if (*ep == 'b' || *ep == 'B') { v *= 512ULL; ep++; }
    if (*ep) return -1;
    *out = v;
    return 0;
}

static const char *char_name(unsigned char c, char buf[8])
{
    switch (c) {
    case '\0': return "\\0";
    case '\a': return "\\a";
    case '\b': return "\\b";
    case '\f': return "\\f";
    case '\n': return "\\n";
    case '\r': return "\\r";
    case '\t': return "\\t";
    case '\v': return "\\v";
    default: break;
    }
    if (c >= 0x20 && c < 0x7f) { buf[0] = (char)c; buf[1] = '\0'; return buf; }
    snprintf(buf, 8, "%03o", c);
    return buf;
}

static const char *char_uname(unsigned char c)
{
    static const char *names[] = {
        "nul", "soh", "stx", "etx", "eot", "enq", "ack", "bel",
        "bs", "ht", "lf", "vt", "ff", "cr", "so", "si",
        "dle", "dc1", "dc2", "dc3", "dc4", "nak", "syn", "etb",
        "can", "em", "sub", "esc", "fs", "gs", "rs", "us"
    };
    if (c < 0x20) return names[c];
    if (c == 0x20) return "sp";
    if (c == 0x7f) return "del";
    return NULL;
}

static void print_line(int mode, unsigned long long off, const unsigned char *data,
                       size_t len, size_t total)
{
    size_t i;
    if (mode == 'C') {
        printf("%08llx", off);
        printf("  ");
        for (i = 0; i < 16; i++) {
            if (i < len) printf("%02x ", data[i]);
            else printf("   ");
        }
        printf("  |");
        for (i = 0; i < len; i++)
            putchar((data[i] >= 0x20 && data[i] < 0x7f) ? data[i] : '.');
        printf("|\n");
        return;
    }
    printf("%07llo", off);
    if (mode == 'b' || mode == 'c' || mode == 'X') {
        for (i = 0; i < 16; i++) {
            if (i < len) {
                if (mode == 'b') printf(" %03o", data[i]);
                else if (mode == 'X') printf("  %02x", data[i]);
                else { char b[8]; printf("%4s", char_name(data[i], b)); }
            } else fputs("    ", stdout);
        }
        (void)total;
        putchar('\n');
        return;
    }
    for (i = 0; i < 8; i++) {
        size_t k = i * 2;
        unsigned v;
        if (k >= len) { fputs("        ", stdout); continue; }
        v = (unsigned)data[k];
        if (k + 1 < len) v |= (unsigned)data[k + 1] << 8;
        if (mode == 'x') printf("    %04x", v);
        else if (mode == 'd') printf("   %05u", v);
        else printf("  %06o", v);
    }
    putchar('\n');
}

/* Custom -e/-f format support. */

struct hunit {
    int iter;
    int bcnt;
    int consumes;
    char *fmt;
};

struct hline {
    struct hunit *units;
    size_t nunits, capu;
    size_t bytes;
    int has_nl;
};

static struct hline *hlines;
static size_t hnlines, hcaplines;

struct outbuf {
    char *s;
    size_t len, cap;
};

static void ob_add(struct outbuf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 128;
        while (nc < b->len + n + 1) nc *= 2;
        b->s = cu_xrealloc(b->s, nc);
        b->cap = nc;
    }
    memcpy(b->s + b->len, s, n);
    b->len += n;
    b->s[b->len] = '\0';
}

static void ob_str(struct outbuf *b, const char *s) { ob_add(b, s, strlen(s)); }

static void ob_pad(struct outbuf *b, size_t n)
{
    while (n-- > 0) ob_add(b, " ", 1);
}

static int fmt_consumes(const char *f)
{
    const char *p;
    for (p = f; *p; p++) {
        if (*p != '%') continue;
        p++;
        if (*p == '%') continue;
        while (*p && strchr("-+ #0", *p)) p++;
        while (*p && isdigit((unsigned char)*p)) p++;
        if (*p == '.') {
            p++;
            while (*p && isdigit((unsigned char)*p)) p++;
        }
        while (*p && strchr("hlLzjt", *p)) p++;
        if (!*p) break;
        if (*p == '_') {
            p++;
            if (!*p) break;
            if (*p == 'a' || *p == 'A') {
                if (p[1] == 'd' || p[1] == 'o' || p[1] == 'x' || p[1] == 'X') p++;
                continue;
            }
            if (*p == 'c' || *p == 'p' || *p == 'u') return 1;
            continue;
        }
        return 1;
    }
    return 0;
}

static char *parse_quoted(const char **pp)
{
    const char *p = *pp;
    struct outbuf b;
    memset(&b, 0, sizeof b);
    if (*p != '"') return NULL;
    p++;
    while (*p && *p != '"') {
        if (*p == '\\') {
            p++;
            if (!*p) break;
            switch (*p) {
            case 'n': ob_add(&b, "\n", 1); p++; break;
            case 't': ob_add(&b, "\t", 1); p++; break;
            case 'r': ob_add(&b, "\r", 1); p++; break;
            case 'f': ob_add(&b, "\f", 1); p++; break;
            case 'b': ob_add(&b, "\b", 1); p++; break;
            case 'a': ob_add(&b, "\a", 1); p++; break;
            case 'v': ob_add(&b, "\v", 1); p++; break;
            case '\\': ob_add(&b, "\\", 1); p++; break;
            case '"': ob_add(&b, "\"", 1); p++; break;
            default:
                if (*p >= '0' && *p <= '7') {
                    int v = 0, n = 0;
                    while (n < 3 && *p >= '0' && *p <= '7') {
                        v = v * 8 + (*p - '0');
                        p++;
                        n++;
                    }
                    {
                        char c = (char)v;
                        ob_add(&b, &c, 1);
                    }
                } else {
                    ob_add(&b, p, 1);
                    p++;
                }
                break;
            }
        } else {
            ob_add(&b, p, 1);
            p++;
        }
    }
    if (*p == '"') p++;
    *pp = p;
    if (!b.s) return cu_xstrdup("");
    return b.s;
}

static void line_add_unit(struct hline *ln, int iter, int bcnt, char *fmt)
{
    struct hunit *u;
    if (ln->nunits == ln->capu) {
        ln->capu = ln->capu ? ln->capu * 2 : 8;
        ln->units = cu_xrealloc(ln->units, ln->capu * sizeof *ln->units);
    }
    u = &ln->units[ln->nunits++];
    u->iter = iter > 0 ? iter : 1;
    u->bcnt = bcnt > 0 ? bcnt : 1;
    u->fmt = fmt;
    u->consumes = fmt_consumes(fmt);
    if (u->consumes) ln->bytes += (size_t)u->iter * (size_t)u->bcnt;
    if (strchr(fmt, '\n')) ln->has_nl = 1;
}

static void line_finish(struct hline *ln, int force)
{
    if (!ln->nunits) return;
    if (!force && !ln->has_nl) return;
    if (hnlines == hcaplines) {
        hcaplines = hcaplines ? hcaplines * 2 : 8;
        hlines = cu_xrealloc(hlines, hcaplines * sizeof *hlines);
    }
    hlines[hnlines++] = *ln;
    memset(ln, 0, sizeof *ln);
}

static void parse_format_spec(const char *s)
{
    struct hline cur;
    memset(&cur, 0, sizeof cur);
    while (*s) {
        while (*s && isspace((unsigned char)*s)) s++;
        if (!*s) break;
        int iter = 1, bcnt = 1;
        if (isdigit((unsigned char)*s)) {
            char *ep;
            long n = strtol(s, &ep, 10);
            s = ep;
            iter = n > 0 ? (int)n : 1;
            if (*s == '/') {
                s++;
                if (isdigit((unsigned char)*s)) {
                    long m = strtol(s, &ep, 10);
                    s = ep;
                    bcnt = m > 0 ? (int)m : 1;
                } else {
                    bcnt = 1;
                }
            }
        }
        while (*s && isspace((unsigned char)*s)) s++;
        if (*s != '"') {
            while (*s && !isspace((unsigned char)*s)) s++;
            continue;
        }
        {
            char *fmt = parse_quoted(&s);
            if (!fmt) break;
            line_add_unit(&cur, iter, bcnt, fmt);
            if (cur.has_nl) line_finish(&cur, 1);
        }
    }
    if (cur.nunits) line_finish(&cur, 1);
}

static void append_padded(struct outbuf *b, const char *s, size_t slen,
                          const char *flags, const char *width, const char *prec)
{
    int left = strchr(flags, '-') != NULL;
    int w = width[0] ? atoi(width) : 0;
    int p = prec[0] ? atoi(prec + 1) : -1;
    if (p >= 0 && (size_t)p < slen) slen = (size_t)p;
    if (!left && w > (int)slen) ob_pad(b, (size_t)(w - (int)slen));
    ob_add(b, s, slen);
    if (left && w > (int)slen) ob_pad(b, (size_t)(w - (int)slen));
}

static void render_fmt(const char *fmt, const unsigned char *data, size_t avail,
                       int bcnt, unsigned long long addr, int missing,
                       struct outbuf *b)
{
    const char *p = fmt;
    (void)avail;
    while (*p) {
        if (*p != '%') { ob_add(b, p, 1); p++; continue; }
        const char *pct = p;
        char flags[32] = "", width[32] = "", prec[32] = "", lenmod[16] = "";
        size_t fi = 0, wi = 0, pi = 0, li = 0;
        char conv;
        p++;
        if (*p == '%') { ob_add(b, "%", 1); p++; continue; }
        while (*p && strchr("-+ #0", *p) && fi + 1 < sizeof flags) flags[fi++] = *p++;
        flags[fi] = '\0';
        while (*p && isdigit((unsigned char)*p) && wi + 1 < sizeof width) width[wi++] = *p++;
        width[wi] = '\0';
        if (*p == '.') {
            prec[pi++] = *p++;
            while (*p && isdigit((unsigned char)*p) && pi + 1 < sizeof prec) prec[pi++] = *p++;
            prec[pi] = '\0';
        }
        while (*p && strchr("hlLzjt", *p) && li + 1 < sizeof lenmod) lenmod[li++] = *p++;
        lenmod[li] = '\0';
        if (!*p) { ob_add(b, pct, (size_t)(p - pct)); break; }
        conv = *p++;
        if (conv == '_') {
            char base = *p ? *p++ : 'c';
            if ((base == 'a' || base == 'A') &&
                (*p == 'd' || *p == 'o' || *p == 'x' || *p == 'X')) {
                base = (base == 'A' ? 'A' : 'a');
                char mode = *p++;
                char cf[128];
                char tmp[128];
                char letter = (base == 'a') ? 'x' : 'x';
                if (mode == 'o') letter = 'o';
                else if (mode == 'd') letter = 'u';
                else if (mode == 'X') letter = 'X';
                snprintf(cf, sizeof cf, "%%%s%s%s%c", flags, width, prec, letter);
                snprintf(tmp, sizeof tmp, cf, addr);
                ob_str(b, tmp);
                continue;
            }
            if (base == 'c') {
                if (missing) {
                    int w = width[0] ? atoi(width) : 0;
                    if (w > 0) ob_pad(b, (size_t)w);
                    continue;
                }
                {
                    char cb[8];
                    const char *nm = char_name(data ? data[0] : 0, cb);
                    append_padded(b, nm, strlen(nm), flags, width, prec);
                }
                continue;
            }
            if (base == 'p') {
                if (missing) {
                    int w = width[0] ? atoi(width) : 0;
                    if (w > 0) ob_pad(b, (size_t)w);
                    continue;
                }
                {
                    unsigned char c = data ? data[0] : 0;
                    char ch = (c >= 0x20 && c < 0x7f) ? (char)c : '.';
                    append_padded(b, &ch, 1, flags, width, prec);
                }
                continue;
            }
            if (base == 'u') {
                unsigned char c = missing ? 0 : (data ? data[0] : 0);
                const char *nm = char_uname(c);
                char cb[2];
                if (missing) {
                    int w = width[0] ? atoi(width) : 0;
                    if (w > 0) ob_pad(b, (size_t)w);
                } else if (nm) {
                    append_padded(b, nm, strlen(nm), flags, width, prec);
                } else {
                    cb[0] = (char)c;
                    cb[1] = '\0';
                    append_padded(b, cb, 1, flags, width, prec);
                }
                continue;
            }
            continue;
        }
        if (conv == 'd' || conv == 'i' || conv == 'u' || conv == 'o' ||
            conv == 'x' || conv == 'X') {
            char cf[160];
            unsigned long long uv = 0;
            long long sv = 0;
            char tmp[256];
            char letter[3] = "ll";
            int k;
            if (missing) {
                int w = width[0] ? atoi(width) : 1;
                if (prec[0]) {
                    int pv = atoi(prec + 1);
                    if (pv > w) w = pv;
                }
                if (w < 1) w = 1;
                ob_pad(b, (size_t)w);
                continue;
            }
            for (k = 0; k < bcnt && data; k++)
                if ((size_t)k < avail)
                    uv |= (unsigned long long)data[k] << (8 * k);
            if (conv == 'd' || conv == 'i') {
                if (bcnt < 8 && (uv & (1ULL << (bcnt * 8 - 1))))
                    uv |= ~0ULL << (bcnt * 8);
                sv = (long long)uv;
                snprintf(cf, sizeof cf, "%%%s%s%s%s%c", flags, width, prec, letter, conv);
                snprintf(tmp, sizeof tmp, cf, sv);
            } else {
                snprintf(cf, sizeof cf, "%%%s%s%s%s%c", flags, width, prec, letter, conv);
                snprintf(tmp, sizeof tmp, cf, uv);
            }
            ob_str(b, tmp);
            continue;
        }
        if (conv == 'c') {
            unsigned char c = missing ? ' ' : (data ? data[0] : 0);
            char cb[2];
            if (missing) {
                int w = width[0] ? atoi(width) : 1;
                ob_pad(b, (size_t)(w > 0 ? w : 1));
            } else {
                cb[0] = (char)c;
                cb[1] = '\0';
                append_padded(b, cb, 1, flags, width, prec);
            }
            continue;
        }
        if (conv == 's') {
            if (missing) {
                int w = width[0] ? atoi(width) : 0;
                ob_pad(b, (size_t)w);
            } else if (data) {
                size_t l = avail < (size_t)(bcnt > 0 ? bcnt : (int)avail) ? avail : (size_t)(bcnt > 0 ? bcnt : (int)avail);
                append_padded(b, (const char *)data, l, flags, width, prec);
            }
            continue;
        }
        ob_add(b, pct, (size_t)(p - pct));
    }
}

int main(int argc, char **argv)
{
    int opt, mode = 'x', verbose = 0, status = 0, i;
    unsigned long long skip = 0, limit = ULLONG_MAX;
    unsigned char *data = NULL, *buf = NULL;
    size_t len = 0, cap = 0, pos = 0;
    FILE *fp = stdin;
    int mode_set = 0;
    int custom = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "bXcCdoxs:n:ve:f:")) != -1) {
        switch (opt) {
        case 'b': mode = 'b'; mode_set = 1; break;
        case 'X': mode = 'X'; mode_set = 1; break;
        case 'c': mode = 'c'; mode_set = 1; break;
        case 'C': mode = 'C'; mode_set = 1; break;
        case 'd': mode = 'd'; mode_set = 1; break;
        case 'o': mode = 'o'; mode_set = 1; break;
        case 'x': mode = 'x'; mode_set = 1; break;
        case 'v': verbose = 1; break;
        case 'e': custom = 1; parse_format_spec(optarg); break;
        case 'f': {
            FILE *ff = fopen(optarg, "r");
            char *line = NULL;
            size_t lcap = 0;
            ssize_t ln;
            if (!ff) { cu_error(1, errno, "%s", optarg); return 1; }
            custom = 1;
            while ((ln = getline(&line, &lcap, ff)) >= 0) {
                if (ln > 0 && line[ln - 1] == '\n') line[--ln] = '\0';
                if (ln == 0 || line[0] == '#') continue;
                parse_format_spec(line);
            }
            free(line);
            fclose(ff);
            break;
        }
        case 's': if (parse_count(optarg, &skip) != 0) { cu_error(1, 0, "invalid offset '%s'", optarg); return 1; } break;
        case 'n': if (parse_count(optarg, &limit) != 0) { cu_error(1, 0, "invalid length '%s'", optarg); return 1; } break;
        default: return 2;
        }
    }
    (void)mode_set;
    if (optind < argc) {
        fp = fopen(argv[optind], "rb");
        if (!fp) { cu_error(1, errno, "%s", argv[optind]); return 1; }
    }
    buf = cu_xmalloc(65536);
    for (;;) {
        size_t n;
        if (skip > 0) {
            size_t want = skip < 65536 ? (size_t)skip : 65536;
            n = fread(buf, 1, want, fp);
            skip -= n;
            if (n < want) break;
            continue;
        }
        if (limit == 0) break;
        {
            size_t want = limit == ULLONG_MAX || limit > 65536 ? 65536 : (size_t)limit;
            n = fread(buf, 1, want, fp);
            if (n == 0) break;
            if (len + n > cap) {
                cap = cap ? cap * 2 : 65536;
                while (cap < len + n) cap *= 2;
                data = cu_xrealloc(data, cap);
            }
            memcpy(data + len, buf, n);
            len += n;
            if (limit != ULLONG_MAX) limit -= n;
        }
    }
    free(buf);
    if (ferror(fp)) { cu_error(0, errno, "read error"); status = 1; }
    if (fp != stdin) fclose(fp);
    if (custom && hnlines > 0) {
        size_t block = 1;
        const unsigned char *last = NULL;
        size_t lastlen = 0;
        int starred = 0;
        size_t li;
        for (li = 0; li < hnlines; li++)
            if (hlines[li].bytes > block) block = hlines[li].bytes;
        while (pos < len) {
            size_t take = len - pos > block ? block : len - pos;
            if (!verbose && last && take == lastlen &&
                memcmp(data + pos, last, take) == 0) {
                if (!starred) { puts("*"); starred = 1; }
                pos += take;
                continue;
            }
            starred = 0;
            for (li = 0; li < hnlines; li++) {
                struct hline *ln = &hlines[li];
                struct outbuf ob;
                size_t off = 0, ui;
                memset(&ob, 0, sizeof ob);
                for (ui = 0; ui < ln->nunits; ui++) {
                    struct hunit *u = &ln->units[ui];
                    if (u->consumes) {
                        int it;
                        for (it = 0; it < u->iter; it++) {
                            size_t uoff = off + (size_t)it * (size_t)u->bcnt;
                            if (uoff >= take) {
                                render_fmt(u->fmt, NULL, 0, u->bcnt,
                                           (unsigned long long)(pos + uoff), 1, &ob);
                            } else if (uoff + (size_t)u->bcnt > take) {
                                unsigned char tmp[16] = {0};
                                size_t have = take - uoff;
                                if (have > sizeof tmp) have = sizeof tmp;
                                memcpy(tmp, data + pos + uoff, have);
                                render_fmt(u->fmt, tmp, (size_t)u->bcnt, u->bcnt,
                                           (unsigned long long)(pos + uoff), 0, &ob);
                            } else {
                                render_fmt(u->fmt, data + pos + uoff,
                                           (size_t)u->bcnt, u->bcnt,
                                           (unsigned long long)(pos + uoff), 0, &ob);
                            }
                        }
                        off += (size_t)u->iter * (size_t)u->bcnt;
                    } else {
                        render_fmt(u->fmt, NULL, 0, 0,
                                   (unsigned long long)(pos + off), 0, &ob);
                    }
                }
                if (ln->has_nl) {
                    size_t e = ob.len;
                    while (e > 0 && ob.s[e - 1] == '\n') e--;
                    if (e < ob.len && e > 0 && ob.s[e - 1] == ' ') {
                        memmove(ob.s + e - 1, ob.s + e, ob.len - e);
                        ob.len--;
                    }
                }
                if (ob.len > 0) fwrite(ob.s, 1, ob.len, stdout);
                free(ob.s);
            }
            last = data + pos;
            lastlen = take;
            pos += take;
        }
    } else if (!custom) {
        const unsigned char *last = NULL;
        size_t lastlen = 0;
        int starred = 0;
        while (pos < len) {
            size_t take = len - pos > 16 ? 16 : len - pos;
            if (!verbose && last && take == lastlen && memcmp(data + pos, last, take) == 0) {
                if (!starred) { puts("*"); starred = 1; }
                pos += take;
                continue;
            }
            starred = 0;
            print_line(mode, (unsigned long long)pos, data + pos, take, 16);
            last = data + pos;
            lastlen = take;
            pos += take;
        }
        if (len > 0) {
            if (mode == 'C') printf("%08llx\n", (unsigned long long)len);
            else printf("%07llo\n", (unsigned long long)len);
        }
    }
    (void)i;
    free(data);
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
