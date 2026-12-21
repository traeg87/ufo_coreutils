#include "cu.h"

#include <errno.h>
#include <float.h>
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

/* Write a run of one byte without allocating the whole run. */
static void out_fill(char c, long long n)
{
    char chunk[65536];
    if (n <= 0) return;
    memset(chunk, c, sizeof chunk);
    while (n > 0 && !write_error) {
        size_t k = n < (long long)sizeof chunk ? (size_t)n : sizeof chunk;
        out_mem(chunk, k);
        n -= (long long)k;
    }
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
    if (errno == ERANGE || end == s || *end != '\0') return -1;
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
    if (errno == ERANGE || end == s || *end != '\0') return -1;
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

static char *fmt_alloc(const char *fmt, long double v)
{
    int n = snprintf(NULL, 0, fmt, v);
    char *b;
    if (n < 0) { status = 1; return NULL; }
    b = cu_xmalloc((size_t)n + 1);
    snprintf(b, (size_t)n + 1, fmt, v);
    return b;
}

static void emit_char(char c, long long width, int left)
{
    long long len = c ? 1 : 0;
    long long pad = width > len ? width - len : 0;
    if (left) {
        if (c) out_mem(&c, 1);
        out_fill(' ', pad);
    } else {
        out_fill(' ', pad);
        if (c) out_mem(&c, 1);
    }
}

static void emit_string(const char *s, int have_prec, long long prec,
                        long long width, int left)
{
    size_t len;
    long long pad;
    if (!s) s = "";
    len = strlen(s);
    if (have_prec && (unsigned long long)prec < (unsigned long long)len)
        len = (size_t)prec;
    pad = width > (long long)len ? width - (long long)len : 0;
    if (left) {
        out_mem(s, len);
        out_fill(' ', pad);
    } else {
        out_fill(' ', pad);
        out_mem(s, len);
    }
}

/*
 * The exact decimal expansion of a binary long double terminates. The largest
 * possible number of fractional digits is -LDBL_MIN_EXP + LDBL_MANT_DIG
 * (about 16445 for x86 long double). Beyond that every digit is zero, so a
 * capped snprintf gives all nonzero digits and large precisions only need
 * streamed zero padding.
 */
static long long float_prec_cap(void)
{
    long long cap = 20000;
    long long need = -(long long)LDBL_MIN_EXP + (long long)LDBL_MANT_DIG + 256;
    if (need > cap) cap = need;
    return cap;
}

static int float_special(const char *core, size_t pfx, size_t len)
{
    size_t i = pfx;
    if (i >= len) return 0;
    if (len - i >= 3) {
        if ((core[i] == 'i' || core[i] == 'I') &&
            (core[i + 1] == 'n' || core[i + 1] == 'N') &&
            (core[i + 2] == 'f' || core[i + 2] == 'F'))
            return 1;
        if ((core[i] == 'n' || core[i] == 'N') &&
            (core[i + 1] == 'a' || core[i + 1] == 'A') &&
            (core[i + 2] == 'n' || core[i + 2] == 'N'))
            return 1;
    }
    return 0;
}

static void emit_float(int plus, int space, int alt, int zero,
                       int have_prec, long long prec, char conv,
                       long double v, long long width, int left)
{
    char fmt[64];
    size_t n = 0;
    char *core;
    size_t len, pfx = 0, ins;
    long long cap = float_prec_cap();
    long long zcount = 0;
    long long total, pad;
    int special;

    fmt[n++] = '%';
    if (plus) fmt[n++] = '+';
    if (space) fmt[n++] = ' ';
    if (alt) fmt[n++] = '#';
    if (have_prec)
        n += (size_t)snprintf(fmt + n, sizeof fmt - n, ".%lld",
                              prec > cap ? cap : prec);
    fmt[n++] = 'L';
    fmt[n++] = conv;
    fmt[n] = '\0';

    core = fmt_alloc(fmt, v);
    if (!core) return;
    len = strlen(core);
    if (len > 0 && (core[0] == '-' || core[0] == '+' || core[0] == ' '))
        pfx = 1;
    special = float_special(core, pfx, len);
    ins = len;

    if (have_prec && prec > cap && !special) {
        if (conv == 'g' || conv == 'G') {
            size_t i;
            if (alt) zcount = prec - cap;
            for (i = len; i > pfx; i--) {
                if (core[i - 1] == 'e' || core[i - 1] == 'E') {
                    ins = i - 1;
                    break;
                }
            }
        } else {
            zcount = prec - cap;
            if (conv == 'e' || conv == 'E') {
                size_t i;
                for (i = len; i > pfx; i--) {
                    if (core[i - 1] == 'e' || core[i - 1] == 'E') {
                        ins = i - 1;
                        break;
                    }
                }
            }
        }
    }

    total = (long long)len + zcount;
    pad = width > total ? width - total : 0;
    if (left) {
        out_mem(core, ins);
        out_fill('0', zcount);
        out_mem(core + ins, len - ins);
        out_fill(' ', pad);
    } else if (zero && !special) {
        out_mem(core, pfx);
        out_fill('0', pad);
        out_mem(core + pfx, ins - pfx);
        out_fill('0', zcount);
        out_mem(core + ins, len - ins);
    } else {
        out_fill(' ', pad);
        out_mem(core, ins);
        out_fill('0', zcount);
        out_mem(core + ins, len - ins);
    }
    free(core);
}

static void emit_integer(char conv, int is_signed, long long sval,
                         unsigned long long uval, int plus, int space,
                         int alt, int zero, int have_prec, long long prec,
                         long long width, int left)
{
    unsigned long long mag;
    int base;
    char digits[32];
    int nd = 0, i;
    char prefix[3];
    int pn = 0;
    long long pzeros = 0, len, pad;

    if (is_signed) {
        if (sval < 0) {
            prefix[pn++] = '-';
            mag = 0ULL - (unsigned long long)sval;
        } else {
            mag = (unsigned long long)sval;
            if (plus) prefix[pn++] = '+';
            else if (space) prefix[pn++] = ' ';
        }
    } else {
        mag = uval;
        if (alt && mag != 0) {
            if (conv == 'x') { prefix[pn++] = '0'; prefix[pn++] = 'x'; }
            else if (conv == 'X') { prefix[pn++] = '0'; prefix[pn++] = 'X'; }
        }
    }
    base = (conv == 'o') ? 8 : (conv == 'x' || conv == 'X') ? 16 : 10;
    if (mag == 0) {
        if (!(have_prec && prec == 0)) digits[nd++] = '0';
    } else {
        while (mag != 0) {
            unsigned d = (unsigned)(mag % (unsigned)base);
            digits[nd++] = (char)(d < 10 ? '0' + d
                                      : (conv == 'X' ? 'A' : 'a') + (d - 10));
            mag /= (unsigned)base;
        }
        for (i = 0; i < nd / 2; i++) {
            char tmp = digits[i];
            digits[i] = digits[nd - 1 - i];
            digits[nd - 1 - i] = tmp;
        }
    }
    if (alt && conv == 'o' && nd == 0) digits[nd++] = '0';
    if (have_prec && prec > (long long)nd) pzeros = prec - (long long)nd;
    if (alt && conv == 'o' && pzeros == 0 && digits[0] != '0') pzeros = 1;

    len = (long long)pn + pzeros + nd;
    pad = width > len ? width - len : 0;
    if (left) {
        out_mem(prefix, (size_t)pn);
        out_fill('0', pzeros);
        out_mem(digits, (size_t)nd);
        out_fill(' ', pad);
    } else if (zero && !have_prec) {
        out_mem(prefix, (size_t)pn);
        out_fill('0', pad + pzeros);
        out_mem(digits, (size_t)nd);
    } else {
        out_fill(' ', pad);
        out_mem(prefix, (size_t)pn);
        out_fill('0', pzeros);
        out_mem(digits, (size_t)nd);
    }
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
                out_mem(p, 1);
                p++;
                continue;
            }
            /* Conversion specification. */
            p++;
            if (*p == '%') {
                out_mem("%", 1);
                p++;
                continue;
            }
            {
                int plus = 0, space = 0, alt = 0, zero = 0, left = 0;
                int have_width = 0, have_prec = 0;
                long long width_ll = 0, prec_ll = 0, width;
                char conv;

                while (*p && strchr("-+ #0", *p)) {
                    switch (*p) {
                    case '-': left = 1; break;
                    case '+': plus = 1; break;
                    case ' ': space = 1; break;
                    case '#': alt = 1; break;
                    case '0': zero = 1; break;
                    }
                    p++;
                }
                if (*p == '*') {
                    p++;
                    if (argi < argc) {
                        const char *s = argv[argi++];
                        if (parse_ll_arg(s, &width_ll) != 0) {
                            bad_num(s);
                            width_ll = 0;
                        }
                    } else {
                        width_ll = 0;
                    }
                    if (width_ll < 0) {
                        left = 1;
                        width_ll = (width_ll == (-9223372036854775807LL - 1))
                                   ? 0 : -width_ll;
                    }
                    if (width_ll > 2147483647LL) width_ll = 2147483647LL;
                    have_width = 1;
                } else if (*p >= '0' && *p <= '9') {
                    while (*p >= '0' && *p <= '9') {
                        if (width_ll <= 2147483647LL) {
                            width_ll = width_ll * 10 + (*p - '0');
                            if (width_ll > 2147483647LL) width_ll = 2147483647LL;
                        }
                        p++;
                    }
                    have_width = 1;
                }
                width = have_width ? width_ll : 0;
                if (*p == '.') {
                    p++;
                    have_prec = 1;
                    prec_ll = 0;
                    if (*p == '*') {
                        p++;
                        if (argi < argc) {
                            const char *s = argv[argi++];
                            if (parse_ll_arg(s, &prec_ll) != 0) {
                                bad_num(s);
                                prec_ll = 0;
                            }
                        } else {
                            prec_ll = 0;
                        }
                        if (prec_ll < 0) have_prec = 0;
                        else if (prec_ll > 2147483647LL) prec_ll = 2147483647LL;
                    } else {
                        while (*p >= '0' && *p <= '9') {
                            if (prec_ll <= 2147483647LL) {
                                prec_ll = prec_ll * 10 + (*p - '0');
                                if (prec_ll > 2147483647LL) prec_ll = 2147483647LL;
                            }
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

                if (conv == 'c') {
                    const char *s = "";
                    if (argi < argc) s = argv[argi++];
                    emit_char(s[0], width, left);
                    continue;
                }

                if (conv == 's' || conv == 'b') {
                    const char *s = "";
                    if (argi < argc) s = argv[argi++];
                    if (conv == 's') {
                        emit_string(s, have_prec, prec_ll, width, left);
                    } else {
                        int stop_here = 0;
                        const char *q = s;
                        scratch.len = 0;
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
                        buf_ch(&scratch, '\0');
                        emit_string(scratch.data, have_prec, prec_ll, width, left);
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
                        emit_integer(conv, 1, v, 0, plus, space, alt, zero,
                                     have_prec, prec_ll, width, left);
                    } else if (conv == 'o' || conv == 'u' || conv == 'x' || conv == 'X') {
                        unsigned long long v;
                        if (parse_ull_arg(s, &v) != 0) {
                            if (s) bad_num(s);
                            v = 0;
                        }
                        emit_integer(conv, 0, 0, v, plus, space, alt, zero,
                                     have_prec, prec_ll, width, left);
                    } else {
                        long double v;
                        if (parse_float_arg(s, &v) != 0) {
                            if (s) bad_num(s);
                            v = 0;
                        }
                        emit_float(plus, space, alt, zero, have_prec, prec_ll,
                                   conv, v, width, left);
                    }
                }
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
