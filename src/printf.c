#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int status = 0;
static int write_error = 0;
static int stop_output = 0;

struct buf {
    char *data;
    size_t len, cap;
};

static void buf_ch(struct buf *b, char c)
{
    if (b->len + 1 > b->cap) {
        b->cap = b->cap ? b->cap * 2 : 32;
        b->data = cu_xrealloc(b->data, b->cap);
    }
    b->data[b->len++] = c;
}

static void out_mem(const char *s, size_t n)
{
    if (write_error || n == 0) return;
    if (fwrite(s, 1, n, stdout) != n) write_error = 1;
}

static void out_ch(char c)
{
    out_mem(&c, 1);
}

/*
 * Handle a backslash escape. *pp points at the character after the backslash.
 * Appends to b. Returns 1 if \c stopped output (only when allow_c).
 */
static int do_escape(const char **pp, struct buf *b, int allow_c, int is_b)
{
    const char *p = *pp;
    char c = *p++;

    switch (c) {
    case 'a': buf_ch(b, '\a'); break;
    case 'b': buf_ch(b, '\b'); break;
    case 'f': buf_ch(b, '\f'); break;
    case 'n': buf_ch(b, '\n'); break;
    case 'r': buf_ch(b, '\r'); break;
    case 't': buf_ch(b, '\t'); break;
    case 'v': buf_ch(b, '\v'); break;
    case '\\': buf_ch(b, '\\'); break;
    case '"': buf_ch(b, '"'); break;
    case '\'': buf_ch(b, '\''); break;
    case 'c':
        if (allow_c) {
            *pp = p;
            return 1;
        }
        buf_ch(b, '\\');
        buf_ch(b, 'c');
        break;
    default:
        if (c >= '0' && c <= '7') {
            int v = c - '0';
            int k = 0;
            int maxmore = (is_b && c == '0') ? 3 : 2;
            while (k < maxmore && *p >= '0' && *p <= '7') {
                v = v * 8 + (*p - '0');
                p++;
                k++;
            }
            buf_ch(b, (char)(v & 0xff));
        } else {
            buf_ch(b, '\\');
            buf_ch(b, c);
        }
        break;
    }
    *pp = p;
    return 0;
}

/* Parse a numeric argument; returns 0 on success. */
static int parse_ll_arg(const char *s, long long *v)
{
    char *end;
    long long x;
    if (!s) { *v = 0; return 0; }
    if (s[0] == '\'' || s[0] == '"') { *v = s[1] ? (long long)(unsigned char)s[1] : 0; return 0; }
    errno = 0;
    x = strtoll(s, &end, 0);
    if (end == s || *end != '\0') return -1;
    *v = x;
    return 0;
}

static int parse_ull_arg(const char *s, unsigned long long *v)
{
    char *end;
    unsigned long long x;
    if (!s) { *v = 0; return 0; }
    if (s[0] == '\'' || s[0] == '"') { *v = s[1] ? (unsigned long long)(unsigned char)s[1] : 0; return 0; }
    errno = 0;
    x = strtoull(s, &end, 0);
    if (end == s || *end != '\0') return -1;
    *v = x;
    return 0;
}

static int parse_float_arg(const char *s, long double *v)
{
    char *end;
    long double x;
    if (!s) { *v = 0; return 0; }
    if (s[0] == '\'' || s[0] == '"') { *v = s[1] ? (long double)(unsigned char)s[1] : 0; return 0; }
    errno = 0;
    x = strtold(s, &end);
    if (end == s || *end != '\0') return -1;
    *v = x;
    return 0;
}

static void bad_num(const char *s)
{
    fprintf(stderr, "%s: '%s' is not a valid number\n", cu_prog, s);
    status = 1;
}

static void emit_ll(const char *fmt, long long v)
{
    int n = snprintf(NULL, 0, fmt, v);
    char *b;
    if (n < 0) { status = 1; return; }
    b = cu_xmalloc((size_t)n + 1);
    snprintf(b, (size_t)n + 1, fmt, v);
    out_mem(b, (size_t)n);
    free(b);
}

static void emit_ull(const char *fmt, unsigned long long v)
{
    int n = snprintf(NULL, 0, fmt, v);
    char *b;
    if (n < 0) { status = 1; return; }
    b = cu_xmalloc((size_t)n + 1);
    snprintf(b, (size_t)n + 1, fmt, v);
    out_mem(b, (size_t)n);
    free(b);
}

static void emit_ld(const char *fmt, long double v)
{
    int n = snprintf(NULL, 0, fmt, v);
    char *b;
    if (n < 0) { status = 1; return; }
    b = cu_xmalloc((size_t)n + 1);
    snprintf(b, (size_t)n + 1, fmt, v);
    out_mem(b, (size_t)n);
    free(b);
}

static void emit_s(const char *fmt, const char *s)
{
    size_t cap = 64;
    char *b;
    int n;
    if (!fmt) return;
    if (!s) s = "";
    for (;;) {
        b = cu_xmalloc(cap);
        n = snprintf(b, cap, fmt, s);
        if (n < 0) { status = 1; free(b); return; }
        if ((size_t)n < cap) break;
        free(b);
        cap = (size_t)n + 1;
    }
    out_mem(b, (size_t)n);
    free(b);
}

int main(int argc, char **argv)
{
    int i = 1;
    const char *format;
    int argi;
    struct buf scratch = { NULL, 0, 0 };

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) i = 2;
    if (i >= argc) {
        cu_error(2, 0, "usage: printf format [argument...]");
        return 2;
    }
    format = argv[i];
    argi = i + 1;

    for (;;) {
        const char *p = format;
        int used = 0;

        while (*p && !stop_output) {
            if (*p == '\\') {
                const char *q = p + 1;
                scratch.len = 0;
                do_escape(&q, &scratch, 0, 0);
                out_mem(scratch.data, scratch.len);
                p = q;
                continue;
            }
            if (*p != '%') {
                out_ch(*p++);
                continue;
            }
            /* Conversion specification. */
            p++;
            if (*p == '%') {
                out_ch('%');
                p++;
                continue;
            }
            {
                char fmt[160];
                size_t fl = 0;
                int lflag = 0, zero_flag = 0, any_flag = 0;
                int width = 0, have_width = 0, have_prec = 0, prec = 0;
                char conv;
                const char *arg = NULL;
                int arg_taken = 0;

                fmt[fl++] = '%';
                while (*p && strchr("-+ #0", *p)) {
                    if (*p == '-') lflag = 1;
                    if (*p == '0') zero_flag = 1;
                    if (fl < sizeof fmt - 1) fmt[fl++] = *p;
                    any_flag = 1;
                    p++;
                }
                (void)any_flag;
                (void)zero_flag;

                if (*p == '*') {
                    long long w = 0;
                    p++;
                    if (argi < argc) {
                        arg = argv[argi++];
                        if (parse_ll_arg(arg, &w) != 0) { bad_num(arg); w = 0; }
                    }
                    if (w < 0) {
                        if (!lflag) { lflag = 1; fmt[fl++] = '-'; }
                        width = (int)(w == (-9223372036854775807LL - 1) ? 0 : -w);
                    } else {
                        width = (int)w;
                    }
                    if (width > 100000000) width = 100000000;
                    fl += (size_t)snprintf(fmt + fl, sizeof fmt - fl, "%d", width);
                    have_width = 1;
                } else if (*p >= '0' && *p <= '9') {
                    while (*p >= '0' && *p <= '9') {
                        width = width * 10 + (*p - '0');
                        if (width > 100000000) width = 100000000;
                        if (fl < sizeof fmt - 1) fmt[fl++] = *p;
                        p++;
                    }
                    have_width = 1;
                }
                if (*p == '.') {
                    p++;
                    have_prec = 1;
                    prec = 0;
                    if (fl < sizeof fmt - 1) fmt[fl++] = '.';
                    if (*p == '*') {
                        long long pr = 0;
                        p++;
                        if (argi < argc) {
                            arg = argv[argi++];
                            if (parse_ll_arg(arg, &pr) != 0) { bad_num(arg); pr = 0; }
                        }
                        if (pr < 0) {
                            /* Negative precision is treated as omitted. */
                            have_prec = 0;
                            fl--;
                        } else {
                            prec = (int)pr;
                            if (prec > 100000000) prec = 100000000;
                            fl += (size_t)snprintf(fmt + fl, sizeof fmt - fl, "%d", prec);
                        }
                    } else {
                        while (*p >= '0' && *p <= '9') {
                            prec = prec * 10 + (*p - '0');
                            if (prec > 100000000) prec = 100000000;
                            if (fl < sizeof fmt - 1) fmt[fl++] = *p;
                            p++;
                        }
                    }
                }
                while (*p && strchr("hljztL", *p)) p++;
                conv = *p;
                if (!conv) {
                    cu_error(0, 0, "format ended with '%%'");
                    status = 1;
                    break;
                }
                p++;
                if (!strchr("diouxXfFeEgGcsb", conv)) {
                    cu_error(0, 0, "invalid conversion '%%%c'", conv);
                    status = 1;
                    break;
                }
                used = 1;

                if (conv != 'b' || 1) {
                    if (argi < argc && conv != 'b') {
                        /* fallthrough: taken below per conversion */
                    }
                }

                if (conv == 'c') {
                    const char *s = "";
                    char c = 0;
                    if (argi < argc) { s = argv[argi++]; arg_taken = 1; }
                    (void)arg_taken;
                    c = s[0];
                    if (!have_width) width = 0;
                    if (lflag) {
                        if (c) out_ch(c);
                        for (int k = 0; k < width - (c ? 1 : 0); k++) out_ch(' ');
                    } else {
                        for (int k = 0; k < width - (c ? 1 : 0); k++) out_ch(' ');
                        if (c) out_ch(c);
                    }
                    continue;
                }

                if (conv == 's' || conv == 'b') {
                    const char *s = "";
                    if (argi < argc) { s = argv[argi++]; }
                    if (conv == 's') {
                        fmt[fl++] = 's';
                        fmt[fl] = '\0';
                        emit_s(fmt, s);
                    } else {
                        int stop_here = 0;
                        fmt[fl++] = 's';
                        fmt[fl] = '\0';
                        scratch.len = 0;
                        {
                            const char *q = s;
                            while (*q) {
                                if (*q == '\\') {
                                    q++;
                                    if (do_escape(&q, &scratch, 1, 1)) {
                                        stop_here = 1;
                                        break;
                                    }
                                } else {
                                    buf_ch(&scratch, *q++);
                                }
                            }
                        }
                        buf_ch(&scratch, '\0');
                        emit_s(fmt, scratch.data);
                        if (stop_here) stop_output = 1;
                    }
                    continue;
                }

                /* Numeric conversions consume one argument. */
                {
                    const char *s = NULL;
                    if (argi < argc) s = argv[argi++];
                    if (conv == 'd' || conv == 'i') {
                        long long v;
                        if (parse_ll_arg(s, &v) != 0) {
                            if (s) bad_num(s);
                            v = 0;
                        }
                        fmt[fl++] = 'l'; fmt[fl++] = 'l'; fmt[fl++] = conv; fmt[fl] = '\0';
                        emit_ll(fmt, v);
                    } else if (conv == 'o' || conv == 'u' || conv == 'x' || conv == 'X') {
                        unsigned long long v;
                        if (parse_ull_arg(s, &v) != 0) {
                            if (s) bad_num(s);
                            v = 0;
                        }
                        fmt[fl++] = 'l'; fmt[fl++] = 'l'; fmt[fl++] = conv; fmt[fl] = '\0';
                        emit_ull(fmt, v);
                    } else {
                        long double v;
                        if (parse_float_arg(s, &v) != 0) {
                            if (s) bad_num(s);
                            v = 0;
                        }
                        fmt[fl++] = 'L'; fmt[fl++] = conv; fmt[fl] = '\0';
                        emit_ld(fmt, v);
                    }
                }
                (void)have_prec; (void)prec;
                (void)have_width; (void)zero_flag; (void)any_flag;
            }
        }
        if (stop_output || !used) break;
        if (argi >= argc) break;
    }

    if (fflush(stdout) != 0 || ferror(stdout)) write_error = 1;
    if (write_error) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    free(scratch.data);
    return status;
}
