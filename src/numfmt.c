#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>

enum unit_mode { U_NONE, U_SI, U_IEC, U_IECI, U_AUTO };
enum round_mode { R_FROM_ZERO, R_UP, R_DOWN, R_TOWARDS_ZERO, R_NEAREST };
enum invalid_mode { I_ABORT, I_FAIL, I_WARN, I_IGNORE };

struct range { long lo, hi; int open_hi; };

struct options {
    int debug;
    int delim; /* -1 means whitespace */
    int zero;
    const char *field_spec;
    const char *format;
    int from;
    long double from_unit;
    int grouping;
    long header;
    int invalid;
    long padding;
    int round;
    const char *suffix;
    int to;
    long double to_unit;
    const char *unit_sep;
};

static int parse_num(const char *tok, const struct options *o,
                     long double *val, int *input_dec)
{
    const char *p = tok;
    const char *end = tok + strlen(tok);
    int neg = 0, digits = 0, dec = 0, seen_dot = 0;
    long double v = 0;
    long double frac = 0.1L;
    size_t slen = o->suffix ? strlen(o->suffix) : 0;
    size_t seplen = o->unit_sep ? strlen(o->unit_sep) : 0;

    while (p < end && isspace((unsigned char)*p)) p++;
    while (end > p && isspace((unsigned char)end[-1])) end--;
    if (p < end && (*p == '+' || *p == '-')) {
        if (*p == '-') neg = 1;
        p++;
    }
    while (p < end && isdigit((unsigned char)*p)) {
        v = v * 10.0L + (long double)(*p - '0');
        digits++;
        p++;
    }
    if (p < end && *p == '.') {
        seen_dot = 1;
        p++;
        while (p < end && isdigit((unsigned char)*p)) {
            v += frac * (long double)(*p - '0');
            frac *= 0.1L;
            dec++;
            digits++;
            p++;
        }
    }
    (void)seen_dot;
    if (digits == 0) return -1;
    if (neg) v = -v;

    /* Optional configured suffix at end of token. */
    if (slen > 0 && (size_t)(end - p) >= slen &&
        strncmp(end - slen, o->suffix, slen) == 0)
        end -= slen;
    if (seplen > 0 && (size_t)(end - p) >= seplen &&
        strncmp(p, o->unit_sep, seplen) == 0)
        p += seplen;
    if (p < end) {
        long pos;
        int exp = 0;
        size_t srem = (size_t)(end - p);
        if (srem == 2 && (p[1] == 'i' || p[1] == 'I')) {
            const char *cp;
            if (o->from != U_IECI && o->from != U_AUTO) return -1;
            cp = strchr("KMGTPEZY", toupper((unsigned char)p[0]));
            if (!cp) return -1;
            pos = cp - "KMGTPEZY";
            exp = (int)pos + 1;
            {
                long double f = 1;
                int k;
                for (k = 0; k < exp; k++) f *= 1024.0L;
                v *= f;
            }
        } else if (srem == 1) {
            long idx;
            long double f = 1;
            int k;
            const char *cp;
            if (o->from == U_NONE) return -1;
            cp = strchr("KMGTPEZY", toupper((unsigned char)p[0]));
            if (!cp) return -1;
            idx = cp - "KMGTPEZY";
            exp = (int)idx + 1;
            for (k = 0; k < exp; k++)
                f *= (o->from == U_SI || o->from == U_AUTO) ? 1000.0L : 1024.0L;
            v *= f;
        } else {
            return -1;
        }
    }
    v *= o->from_unit;
    *val = v;
    *input_dec = dec;
    return 0;
}

static long double round_value(long double v, int dec, int mode)
{
    long double scale = 1;
    long double x;
    long long q;
    int i;
    for (i = 0; i < dec; i++) scale *= 10.0L;
    x = v * scale;
    if (x > 9.0e18L || x < -9.0e18L) return v;
    switch (mode) {
    case R_UP:
        q = (long long)x;
        if ((long double)q < x) q++;
        break;
    case R_DOWN:
        q = (long long)x;
        if ((long double)q > x) q--;
        break;
    case R_TOWARDS_ZERO:
        q = (long long)x;
        break;
    case R_NEAREST:
        if (x >= 0) {
            long double t = (long double)(long long)x;
            long double frac = x - t;
            q = (long long)t;
            if (frac > 0.5L) q++;
            else if (frac == 0.5L && (q & 1)) q++;
        } else {
            long double ax = -x;
            long double t = (long double)(long long)ax;
            long double frac = ax - t;
            q = (long long)t;
            if (frac > 0.5L) q++;
            else if (frac == 0.5L && (q & 1)) q++;
            q = -q;
        }
        break;
    default /* R_FROM_ZERO */:
        q = (long long)x;
        if (x >= 0) { if ((long double)q < x) q++; }
        else { if ((long double)q > x) q--; }
        break;
    }
    return (long double)q / scale;
}

static void group_digits(char *s, size_t cap)
{
    struct lconv *lc = localeconv();
    const char *sep = lc && lc->thousands_sep ? lc->thousands_sep : "";
    const char *grp = lc && lc->grouping ? lc->grouping : "";
    size_t seplen;
    if (*sep == '\0' || *grp == '\0') {
        const char *loc = getenv("LC_ALL");
        if (!loc || !*loc) loc = getenv("LC_NUMERIC");
        if (!loc || !*loc) loc = getenv("LANG");
        if (loc && (strcmp(loc, "en") == 0 || strncmp(loc, "en_", 3) == 0)) {
            sep = ",";
            grp = "\003";
        }
    }
    seplen = strlen(sep);
    char digitbuf[256], out[512];
    size_t start = 0, digits_start, digits_end, len, i, opos = 0;
    int group_idx = 0;
    size_t group_size;
    (void)cap;
    if (seplen == 0 || strlen(s) >= sizeof digitbuf || strlen(sep) >= 64) return;
    len = strlen(s);
    while (start < len && !isdigit((unsigned char)s[start])) start++;
    if (start >= len) return;
    digits_start = start;
    digits_end = start;
    while (digits_end < len && isdigit((unsigned char)s[digits_end])) digits_end++;
    if (digits_end - digits_start <= 1) return;
    group_size = (unsigned char)grp[0];
    if (group_size == 0 || group_size == 127) return;
    memcpy(digitbuf, s + digits_start, digits_end - digits_start);
    digitbuf[digits_end - digits_start] = '\0';
    memcpy(out, s, digits_start);
    opos = digits_start;
    for (i = 0; i < strlen(digitbuf); i++) {
        size_t remaining;
        if (i > 0) {
            remaining = strlen(digitbuf) - i;
            if (group_idx > 0 || group_size) {
                if (remaining % group_size == 0) {
                    memcpy(out + opos, sep, seplen);
                    opos += seplen;
                }
            }
        }
        out[opos++] = digitbuf[i];
    }
    if (opos + len - digits_end >= sizeof out) return;
    memcpy(out + opos, s + digits_end, len - digits_end + 1);
    strncpy(s, out, cap - 1);
    s[cap - 1] = '\0';
}

static int build_format(const char *fmt, int dec, int *grouping)
{
    char out[256];
    size_t i = 0, o = 0;
    int seen = 0, has_prec = 0, conv = 0;
    while (fmt[i] && o + 4 < sizeof out) {
        char c = fmt[i++];
        if (c == '%' && fmt[i] == '%') { out[o++] = '%'; out[o++] = '%'; continue; }
        if (c == '%') {
            seen = 1;
            out[o++] = '%';
            while (fmt[i] && fmt[i] != 'f' && fmt[i] != 'F') {
                if (fmt[i] == '\'') { *grouping = 1; i++; continue; }
                if (fmt[i] == '.') has_prec = 1;
                if (!strchr("-+ #0'0123456789.", fmt[i])) return -1;
                out[o++] = fmt[i++];
            }
            if (fmt[i] != 'f' && fmt[i] != 'F') return -1;
            i++;
            if (!has_prec) {
                int n = snprintf(out + o, sizeof out - o, ".%d", dec);
                o += (size_t)n;
            }
            out[o++] = 'f';
            conv++;
            continue;
        }
        out[o++] = c;
    }
    out[o] = '\0';
    if (!seen || conv != 1) return -1;
    /* Use caller-provided buffer via static copy. */
    {
        static char saved[256];
        strcpy(saved, out);
        (void)saved;
    }
    /* store in fmt pointer via caller impossible; return via static */
    return 0;
}

static char built_format[256];

static int make_format(const char *fmt, int dec, int *grouping)
{
    int rc = build_format(fmt, dec, grouping);
    /* build_format writes into local out; redo into built_format */
    if (rc == 0) {
        /* regenerate directly */
        size_t i = 0, o = 0;
        int has_prec = 0;
        *grouping = 0;
        while (fmt[i] && o + 4 < sizeof built_format) {
            char c = fmt[i++];
            if (c == '%') {
                built_format[o++] = '%';
                while (fmt[i] && fmt[i] != 'f' && fmt[i] != 'F') {
                    if (fmt[i] == '\'') { *grouping = 1; i++; continue; }
                    if (fmt[i] == '.') has_prec = 1;
                    built_format[o++] = fmt[i++];
                }
                i++;
                if (!has_prec) {
                    int n = snprintf(built_format + o, sizeof built_format - o, ".%d", dec);
                    o += (size_t)n;
                }
                built_format[o++] = 'f';
            } else built_format[o++] = c;
        }
        built_format[o] = '\0';
    }
    return rc;
}

static int is_selected(const struct range *rs, size_t nr, long field)
{
    size_t i;
    if (nr == 0) return field == 1;
    for (i = 0; i < nr; i++) {
        if (field < rs[i].lo) continue;
        if (rs[i].open_hi || field <= rs[i].hi) return 1;
    }
    return 0;
}

static int parse_ranges(const char *spec, struct range **out, size_t *nout)
{
    struct range *rs = NULL;
    size_t n = 0, cap = 0;
    const char *p = spec ? spec : "1";
    if (!*p) return -1;
    while (*p) {
        const char *comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        char part[64];
        char *dash;
        struct range r;
        if (len == 0 || len >= sizeof part) { free(rs); return -1; }
        memcpy(part, p, len);
        part[len] = '\0';
        dash = strchr(part, '-');
        if (!dash) {
            char *end = NULL;
            long v = strtol(part, &end, 10);
            if (!end || *end != '\0' || v < 1) { free(rs); return -1; }
            r.lo = v; r.hi = v; r.open_hi = 0;
        } else if (dash == part && dash[1] == '\0') {
            r.lo = 1; r.hi = 0; r.open_hi = 1;
        } else if (dash[1] == '\0') {
            char *end = NULL;
            long v = strtol(part, &end, 10);
            if (!end || *end != '\0' || v < 1) { free(rs); return -1; }
            r.lo = v; r.hi = 0; r.open_hi = 1;
        } else {
            char *e1 = NULL, *e2 = NULL;
            long a, b;
            *dash = '\0';
            if (!part[0]) {
                a = 1;
            } else {
                a = strtol(part, &e1, 10);
                if (!e1 || *e1 != '\0' || a < 1) { free(rs); return -1; }
            }
            b = strtol(dash + 1, &e2, 10);
            if (!e2 || *e2 != '\0' || b < a) { free(rs); return -1; }
            r.lo = a; r.hi = b; r.open_hi = 0;
        }
        if (n == cap) {
            cap = cap ? cap * 2 : 4;
            rs = cu_xrealloc(rs, cap * sizeof *rs);
        }
        rs[n++] = r;
        if (!comma) break;
        p = comma + 1;
        if (!*p) { free(rs); return -1; }
    }
    *out = rs;
    *nout = n;
    return 0;
}

static int format_number(long double v, int input_dec, const struct options *o,
                         char *out, size_t outcap)
{
    int grouping = o->grouping;
    int dec = input_dec > 0 ? input_dec : 0;
    long double work = v;
    const char *unit = "";
    char numbuf[256];
    char tail[256];
    int e = 0;
    long double to_unit = o->to_unit != 0 ? o->to_unit : 1.0L;

    if (o->to != U_NONE) {
        long double base = (o->to == U_SI) ? 1000.0L : 1024.0L;
        const char *suffixes;
        if (o->to == U_SI) suffixes = "kMGTPEZY";
        else if (o->to == U_IEC) suffixes = "KMGTPEZY";
        else suffixes = "KiMiGiTiPiEiZiYi";
        while (e < 8 && (work >= base || work <= -base)) {
            work /= base;
            e++;
        }
        work /= to_unit;
        if (o->to == U_IECI) {
            static char ubuf[4];
            ubuf[0] = suffixes[(e - 1) * 2];
            ubuf[1] = 'i';
            ubuf[2] = '\0';
            unit = e > 0 ? ubuf : "";
        } else {
            static char ubuf[2];
            ubuf[0] = e > 0 ? suffixes[e - 1] : '\0';
            ubuf[1] = '\0';
            unit = e > 0 ? ubuf : "";
        }
        dec = o->format ? 1 : (e > 0 ? 1 : 0);
    } else {
        work /= to_unit;
        dec = input_dec;
    }

    if (o->format) {
        const char *fmt = o->format;
        int has_prec = 0;
        size_t i;
        for (i = 0; fmt[i]; i++) {
            if (fmt[i] == '%') {
                size_t j = i + 1;
                while (fmt[j] && fmt[j] != 'f' && fmt[j] != 'F') {
                    if (fmt[j] == '.') has_prec = 1;
                    j++;
                }
                if (fmt[j] == 'f' || fmt[j] == 'F') break;
            }
        }
        if (!has_prec) dec = (o->to != U_NONE) ? 1 : (input_dec > 0 ? input_dec : 0);
        else {
            /* determine explicit precision */
            for (i = 0; fmt[i]; i++) {
                if (fmt[i] == '%') {
                    size_t j = i + 1;
                    while (fmt[j] && fmt[j] != 'f' && fmt[j] != 'F') {
                        if (fmt[j] == '.') {
                            dec = atoi(fmt + j + 1);
                            break;
                        }
                        j++;
                    }
                    break;
                }
            }
        }
        if (make_format(fmt, dec, &grouping) != 0) return -1;
        work = round_value(work, dec, o->round);
        if (grouping) {
            char fmtclean[256];
            size_t i = 0, j = 0;
            while (built_format[i] && j + 1 < sizeof fmtclean) {
                if (built_format[i] == '%' && built_format[i + 1] == '%') {
                    fmtclean[j++] = built_format[i++];
                    fmtclean[j++] = built_format[i++];
                    continue;
                }
                if (built_format[i] == '\'' || built_format[i] == '`') { i++; continue; }
                fmtclean[j++] = built_format[i++];
            }
            fmtclean[j] = '\0';
            snprintf(numbuf, sizeof numbuf, fmtclean, (double)work);
        } else {
            snprintf(numbuf, sizeof numbuf, built_format, (double)work);
        }
    } else {
        int rm = o->round;
        if (o->to != U_NONE) {
            if (e > 0) dec = 1;
            else if (rm == R_FROM_ZERO) rm = R_NEAREST;
        }
        work = round_value(work, dec, rm);
        snprintf(numbuf, sizeof numbuf, "%.*Lf", dec, work);
        if (o->to == U_NONE && o->from != U_NONE && input_dec > 0) {
            /* trim trailing zeros from fractional part */
            char *dot = strchr(numbuf, '.');
            if (dot) {
                char *endp = numbuf + strlen(numbuf) - 1;
                while (endp > dot && *endp == '0') *endp-- = '\0';
                if (endp == dot) *endp = '\0';
            }
        }
    }
    if (grouping && !o->format) group_digits(numbuf, sizeof numbuf);
    else if (grouping && o->format) group_digits(numbuf, sizeof numbuf);

    tail[0] = '\0';
    if (unit[0] || (o->suffix && o->suffix[0])) {
        const char *sep = (o->unit_sep && o->unit_sep[0]) ? o->unit_sep : "";
        snprintf(tail, sizeof tail, "%s%s%s", sep, unit, o->suffix ? o->suffix : "");
    }
    if (o->padding != 0) {
        long width = o->padding < 0 ? -o->padding : o->padding;
        size_t len = strlen(numbuf) + strlen(tail);
        if ((long)len < width) {
            size_t pad = (size_t)width - len;
            if (o->padding > 0)
                snprintf(out, outcap, "%*s%s%s", (int)pad, "", numbuf, tail);
            else
                snprintf(out, outcap, "%s%s%*s", numbuf, tail, (int)pad, "");
            return 0;
        }
    }
    snprintf(out, outcap, "%s%s", numbuf, tail);
    return 0;
}

static int process_token(const char *tok, const struct options *o, int *status)
{
    long double v;
    int dec = 0;
    if (parse_num(tok, o, &v, &dec) != 0) {
        if (o->invalid == I_ABORT) {
            cu_error(0, 0, "invalid number: '%s'", tok);
            *status = 2;
            return -1;
        }
        if (o->invalid == I_FAIL) {
            cu_error(0, 0, "invalid number: '%s'", tok);
            *status = 2;
        } else if (o->invalid == I_WARN || o->debug) {
            cu_error(0, 0, "invalid number: '%s'", tok);
        }
        fputs(tok, stdout);
        return 0;
    }
    {
        char out[512];
        if (format_number(v, dec, o, out, sizeof out) != 0) {
            cu_error(0, 0, "invalid format: '%s'", o->format ? o->format : "");
            *status = 2;
            return -1;
        }
        fputs(out, stdout);
    }
    return 0;
}

static int process_line(const char *line, const struct options *o,
                        const struct range *rs, size_t nr, int *status)
{
    size_t len = strlen(line), i = 0;
    long field = 0;
    char tok[4096];

    if (o->delim >= 0) {
        int dch = o->delim;
        while (i <= len) {
            size_t start = i;
            while (i < len && (unsigned char)line[i] != dch) i++;
            field++;
            if (is_selected(rs, nr, field) && i > start) {
                size_t n = i - start;
                if (n >= sizeof tok) n = sizeof tok - 1;
                memcpy(tok, line + start, n);
                tok[n] = '\0';
                if (process_token(tok, o, status) != 0) return -1;
            } else {
                fwrite(line + start, 1, i - start, stdout);
            }
            if (i < len) { putchar(line[i]); i++; }
            else break;
        }
    } else {
        while (i < len) {
            size_t start, ws = i;
            while (i < len && isspace((unsigned char)line[i])) i++;
            if (i > ws) fwrite(line + ws, 1, i - ws, stdout);
            if (i >= len) break;
            start = i;
            while (i < len && !isspace((unsigned char)line[i])) i++;
            field++;
            if (is_selected(rs, nr, field)) {
                size_t n = i - start;
                if (n >= sizeof tok) n = sizeof tok - 1;
                memcpy(tok, line + start, n);
                tok[n] = '\0';
                if (process_token(tok, o, status) != 0) return -1;
            } else {
                fwrite(line + start, 1, i - start, stdout);
            }
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    struct options o;
    const char *field_spec = NULL;
    int i, status = 0, nops = 0;
    const char **ops;
    struct range *rs = NULL;
    size_t nr = 0;
    int c;

    memset(&o, 0, sizeof o);
    o.delim = -1;
    o.from = U_NONE;
    o.from_unit = 1;
    o.to = U_NONE;
    o.to_unit = 1;
    o.header = 0;
    o.invalid = I_ABORT;
    o.round = R_FROM_ZERO;
    setlocale(LC_ALL, "");

    cu_init(argv[0]);
    ops = cu_xmalloc((size_t)(argc > 1 ? argc : 1) * sizeof *ops);
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *val = NULL;
        const char *name;
        if (strcmp(a, "--") == 0) {
            for (i++; i < argc; i++) ops[nops++] = argv[i];
            break;
        }
        if (a[0] != '-' || a[1] == '\0') { ops[nops++] = a; continue; }
        if (a[1] == '-') {
            const char *eq = strchr(a + 2, '=');
            size_t nl = eq ? (size_t)(eq - a - 2) : strlen(a + 2);
            name = a + 2;
            if (nl == 4 && strncmp(name, "help", 4) == 0) {
                printf("Usage: numfmt [OPTION]... [NUMBER]...\n");
                free(ops);
                return 0;
            }
            if (nl == 7 && strncmp(name, "version", 7) == 0) {
                printf("%s (ufo-coreutils) 1.0\nProfile: %s\n", cu_prog, cu_profile_name());
                free(ops);
                return 0;
            }
#define NEEDVAL() do { \
    if (eq) val = eq + 1; \
    else if (i + 1 < argc) val = argv[++i]; \
    else { cu_error(0, 0, "option '--%.*s' requires an argument", (int)nl, name); free(ops); return 1; } \
} while (0)
            if (nl == 7 && strncmp(name, "debug", 5) == 0) o.debug = 1;
            else if (nl == 9 && strncmp(name, "delimiter", nl) == 0) {
                NEEDVAL();
                o.delim = (unsigned char)val[0];
            } else if (nl == 5 && strncmp(name, "field", nl) == 0) {
                NEEDVAL(); field_spec = val;
            } else if (nl == 6 && strncmp(name, "format", nl) == 0) {
                NEEDVAL(); o.format = val;
            } else if (nl == 4 && strncmp(name, "from", nl) == 0) {
                NEEDVAL();
                if (strcmp(val, "none") == 0) o.from = U_NONE;
                else if (strcmp(val, "si") == 0) o.from = U_SI;
                else if (strcmp(val, "iec") == 0) o.from = U_IEC;
                else if (strcmp(val, "iec-i") == 0) o.from = U_IECI;
                else if (strcmp(val, "auto") == 0) o.from = U_AUTO;
                else { cu_error(0, 0, "invalid argument '%s' for '--from'", val); free(ops); return 1; }
            } else if (nl == 10 && strncmp(name, "from-unit", nl) == 0) {
                NEEDVAL(); o.from_unit = strtold(val, NULL);
            } else if (nl == 8 && strncmp(name, "grouping", nl) == 0) {
                o.grouping = 1;
            } else if (nl == 6 && strncmp(name, "header", nl) == 0) {
                if (eq) o.header = strtol(eq + 1, NULL, 10);
                else o.header = 1;
            } else if (nl == 7 && strncmp(name, "invalid", nl) == 0) {
                NEEDVAL();
                if (strcmp(val, "abort") == 0) o.invalid = I_ABORT;
                else if (strcmp(val, "fail") == 0) o.invalid = I_FAIL;
                else if (strcmp(val, "warn") == 0) o.invalid = I_WARN;
                else if (strcmp(val, "ignore") == 0) o.invalid = I_IGNORE;
                else { cu_error(0, 0, "invalid argument '%s' for '--invalid'", val); free(ops); return 1; }
            } else if (nl == 7 && strncmp(name, "padding", nl) == 0) {
                NEEDVAL(); o.padding = strtol(val, NULL, 10);
            } else if (nl == 5 && strncmp(name, "round", nl) == 0) {
                NEEDVAL();
                if (strcmp(val, "up") == 0) o.round = R_UP;
                else if (strcmp(val, "down") == 0) o.round = R_DOWN;
                else if (strcmp(val, "from-zero") == 0) o.round = R_FROM_ZERO;
                else if (strcmp(val, "towards-zero") == 0) o.round = R_TOWARDS_ZERO;
                else if (strcmp(val, "nearest") == 0) o.round = R_NEAREST;
                else { cu_error(0, 0, "invalid argument '%s' for '--round'", val); free(ops); return 1; }
            } else if (nl == 6 && strncmp(name, "suffix", nl) == 0) {
                NEEDVAL(); o.suffix = val;
            } else if (nl == 2 && strncmp(name, "to", nl) == 0) {
                NEEDVAL();
                if (strcmp(val, "none") == 0) o.to = U_NONE;
                else if (strcmp(val, "si") == 0) o.to = U_SI;
                else if (strcmp(val, "iec") == 0) o.to = U_IEC;
                else if (strcmp(val, "iec-i") == 0) o.to = U_IECI;
                else { cu_error(0, 0, "invalid argument '%s' for '--to'", val); free(ops); return 1; }
            } else if (nl == 7 && strncmp(name, "to-unit", nl) == 0) {
                NEEDVAL(); o.to_unit = strtold(val, NULL);
            } else if (nl == 14 && strncmp(name, "unit-separator", nl) == 0) {
                NEEDVAL(); o.unit_sep = val;
            } else if (nl == 15 && strncmp(name, "zero-terminated", nl) == 0) {
                o.zero = 1;
            } else {
                cu_error(0, 0, "unrecognized option '--%.*s'", (int)nl, name);
                free(ops);
                return 1;
            }
#undef NEEDVAL
            continue;
        }
        {
            const char *p = a + 1;
            while (*p) {
                c = (unsigned char)*p++;
                switch (c) {
                case 'z': o.zero = 1; break;
                case 'd':
                    if (*p) { o.delim = (unsigned char)*p; p += strlen(p); }
                    else if (i + 1 < argc) o.delim = (unsigned char)argv[++i][0];
                    else { cu_error(0, 0, "option requires an argument -- 'd'"); free(ops); return 1; }
                    break;
                default:
                    cu_error(0, 0, "invalid option -- '%c'", c);
                    free(ops);
                    return 1;
                }
            }
        }
    }
    if (parse_ranges(field_spec, &rs, &nr) != 0) {
        cu_error(0, 0, "invalid field specification: '%s'", field_spec ? field_spec : "");
        free(ops);
        return 1;
    }
    if (o.format && make_format(o.format, 1, &i) != 0) {
        cu_error(0, 0, "invalid format: '%s'", o.format);
        free(rs); free(ops);
        return 1;
    }
    if (nops == 0) {
        char *line = NULL;
        size_t cap = 0;
        ssize_t n;
        int delim = o.zero ? '\0' : '\n';
        long header_left = o.header;
        while ((n = getdelim(&line, &cap, delim, stdin)) >= 0) {
            int had_delim = n > 0 && line[n - 1] == (char)delim;
            if (had_delim) line[--n] = '\0';
            if (header_left > 0) {
                fputs(line, stdout);
                header_left--;
            } else {
                if (process_line(line, &o, rs, nr, &status) != 0) {
                    free(line);
                    line = NULL;
                    break;
                }
            }
            if (had_delim) fputc(delim, stdout);
        }
        free(line);
    } else {
        long header_left = o.header;
        for (i = 0; i < nops; i++) {
            if (header_left > 0) {
                fputs(ops[i], stdout);
                header_left--;
            } else {
                if (process_line(ops[i], &o, rs, nr, &status) != 0) break;
            }
            fputc(o.zero ? '\0' : '\n', stdout);
        }
    }
    free(rs);
    free(ops);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 2;
    }
    return status;
}
