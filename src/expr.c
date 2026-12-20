#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <locale.h>
#include <regex.h>
#include <stdlib.h>
#include <string.h>

static char **tok;
static int ntok, pos, failed;

static void expr_fail(const char *msg)
{
    if (!failed) fprintf(stderr, "%s: %s\n", cu_prog, msg);
    failed = 1;
}

static char *dup_val(const char *s)
{
    return cu_xstrdup(s);
}

static char *int_val(intmax_t v)
{
    char buf[64];
    snprintf(buf, sizeof buf, "%" PRIdMAX, v);
    return dup_val(buf);
}

static int is_int_str(const char *s)
{
    const char *p = s;
    if (!s || !*s) return 0;
    if (*p == '-' || *p == '+') p++;
    if (!*p) return 0;
    for (; *p; p++)
        if (*p < '0' || *p > '9') return 0;
    return 1;
}

static int parse_int(const char *s, intmax_t *out)
{
    char *end;
    intmax_t v;
    if (!is_int_str(s)) return -1;
    errno = 0;
    v = strtoimax(s, &end, 10);
    if (errno == ERANGE || *end != '\0') return -1;
    *out = v;
    return 0;
}

static int truthy(const char *s)
{
    intmax_t v;
    if (!s || !*s) return 0;
    if (is_int_str(s) && parse_int(s, &v) == 0) return v != 0;
    return 1;
}

static char *to_int_or_fail(const char *s, intmax_t *out)
{
    if (parse_int(s, out) != 0) {
        expr_fail("non-integer argument");
        return NULL;
    }
    return (char *)1;
}

static char *regex_match(const char *s, const char *pat)
{
    regex_t re;
    regmatch_t pm[2];
    char *anchored;
    int rc;

    if (pat[0] == '^') anchored = dup_val(pat);
    else {
        anchored = cu_xmalloc(strlen(pat) + 2);
        anchored[0] = '^';
        strcpy(anchored + 1, pat);
    }
    rc = regcomp(&re, anchored, 0);
    free(anchored);
    if (rc != 0) {
        expr_fail("invalid regular expression");
        return dup_val("0");
    }
    rc = regexec(&re, s, 2, pm, 0);
    if (rc != 0) {
        regfree(&re);
        return dup_val("0");
    }
    if (re.re_nsub > 0) {
        if (pm[1].rm_so < 0 || pm[1].rm_eo < pm[1].rm_so) {
            regfree(&re);
            return dup_val("");
        }
        {
            char *r = cu_xstrndup(s + pm[1].rm_so, (size_t)(pm[1].rm_eo - pm[1].rm_so));
            regfree(&re);
            return r;
        }
    }
    {
        intmax_t len = (intmax_t)(pm[0].rm_eo - pm[0].rm_so);
        regfree(&re);
        return int_val(len);
    }
}

static char *arith(const char *a, const char *op, const char *b)
{
    intmax_t x, y, r = 0;
    if (to_int_or_fail(a, &x) == NULL || to_int_or_fail(b, &y) == NULL)
        return dup_val("0");
    if (strcmp(op, "+") == 0) {
        if ((y > 0 && x > INTMAX_MAX - y) || (y < 0 && x < INTMAX_MIN - y)) {
            expr_fail("integer overflow");
            return dup_val("0");
        }
        r = x + y;
    } else if (strcmp(op, "-") == 0) {
        if ((y < 0 && x > INTMAX_MAX + y) || (y > 0 && x < INTMAX_MIN + y)) {
            expr_fail("integer overflow");
            return dup_val("0");
        }
        r = x - y;
    } else if (strcmp(op, "*") == 0) {
        if (x != 0 && y != 0) {
            if (x > 0) {
                if (y > 0 && x > INTMAX_MAX / y) { expr_fail("integer overflow"); return dup_val("0"); }
                if (y < 0 && y < INTMAX_MIN / x) { expr_fail("integer overflow"); return dup_val("0"); }
            } else {
                if (y > 0 && x < INTMAX_MIN / y) { expr_fail("integer overflow"); return dup_val("0"); }
                if (y < 0 && x < INTMAX_MAX / y) { expr_fail("integer overflow"); return dup_val("0"); }
            }
        }
        r = x * y;
    } else if (strcmp(op, "/") == 0 || strcmp(op, "%") == 0) {
        if (y == 0) {
            expr_fail("division by zero");
            return dup_val("0");
        }
        if (x == INTMAX_MIN && y == -1) {
            expr_fail("integer overflow");
            return dup_val("0");
        }
        r = (strcmp(op, "/") == 0) ? x / y : x % y;
    }
    return int_val(r);
}

static char *compare_vals(const char *a, const char *op, const char *b)
{
    intmax_t x, y;
    int c;
    if (is_int_str(a) && is_int_str(b) && parse_int(a, &x) == 0 && parse_int(b, &y) == 0) {
        c = (x > y) - (x < y);
    } else {
        c = strcoll(a, b);
    }
    if (strcmp(op, "=") == 0) return dup_val(c == 0 ? "1" : "0");
    if (strcmp(op, "!=") == 0) return dup_val(c != 0 ? "1" : "0");
    if (strcmp(op, "<") == 0) return dup_val(c < 0 ? "1" : "0");
    if (strcmp(op, "<=") == 0) return dup_val(c <= 0 ? "1" : "0");
    if (strcmp(op, ">") == 0) return dup_val(c > 0 ? "1" : "0");
    if (strcmp(op, ">=") == 0) return dup_val(c >= 0 ? "1" : "0");
    return dup_val("0");
}

static int is_operator(const char *s)
{
    static const char *ops[] = {
        "|", "&", "=", "!=", "<", "<=", ">", ">=", "+", "-", "*", "/", "%",
        ":", ")", NULL
    };
    int i;
    for (i = 0; ops[i]; i++)
        if (strcmp(s, ops[i]) == 0) return 1;
    return 0;
}

static char *parse_or(void);

static char *parse_primary(void)
{
    const char *t;
    if (pos >= ntok) { expr_fail("syntax error"); return dup_val("0"); }
    t = tok[pos];
    if (strcmp(t, "(") == 0) {
        char *v;
        pos++;
        v = parse_or();
        if (pos >= ntok || strcmp(tok[pos], ")") != 0) {
            expr_fail("syntax error");
            return dup_val("0");
        }
        pos++;
        return v;
    }
    if (strcmp(t, "length") == 0) {
        char *a;
        pos++;
        a = parse_primary();
        {
            intmax_t n = (intmax_t)strlen(a);
            free(a);
            return int_val(n);
        }
    }
    if (strcmp(t, "substr") == 0) {
        char *s, *p, *l;
        intmax_t pi = 0, li = 0;
        pos++;
        s = parse_primary();
        p = parse_primary();
        l = parse_primary();
        if (!failed && (to_int_or_fail(p, &pi) == NULL || to_int_or_fail(l, &li) == NULL)) {
            free(s); free(p); free(l);
            return dup_val("0");
        }
        {
            intmax_t slen = (intmax_t)strlen(s);
            char *r;
            if (pi < 1 || li < 1 || pi > slen) r = dup_val("");
            else {
                intmax_t avail = slen - pi + 1;
                intmax_t take = li < avail ? li : avail;
                r = cu_xstrndup(s + pi - 1, (size_t)take);
            }
            free(s); free(p); free(l);
            return r;
        }
    }
    if (strcmp(t, "index") == 0) {
        char *s, *c;
        pos++;
        s = parse_primary();
        c = parse_primary();
        {
            char *found = strpbrk(s, c);
            intmax_t idx = found ? (intmax_t)(found - s) + 1 : 0;
            free(s); free(c);
            return int_val(idx);
        }
    }
    if (strcmp(t, "match") == 0) {
        char *s, *pat;
        pos++;
        s = parse_primary();
        pat = parse_primary();
        {
            char *r = regex_match(s, pat);
            free(s); free(pat);
            return r;
        }
    }
    if (is_int_str(t)) {
        pos++;
        return dup_val(t);
    }
    if (is_operator(t)) {
        expr_fail("syntax error");
        return dup_val("0");
    }
    pos++;
    return dup_val(t);
}

static char *parse_colon(void)
{
    char *v = parse_primary();
    while (pos < ntok && strcmp(tok[pos], ":") == 0) {
        char *pat, *r;
        pos++;
        pat = parse_primary();
        r = regex_match(v, pat);
        free(v);
        free(pat);
        v = r;
    }
    return v;
}

static char *parse_mul(void)
{
    char *v = parse_colon();
    while (pos < ntok && (strcmp(tok[pos], "*") == 0 || strcmp(tok[pos], "/") == 0 ||
                          strcmp(tok[pos], "%") == 0)) {
        const char *op = tok[pos++];
        char *w = parse_colon();
        char *r = arith(v, op, w);
        free(v); free(w);
        v = r;
    }
    return v;
}

static char *parse_add(void)
{
    char *v = parse_mul();
    while (pos < ntok && (strcmp(tok[pos], "+") == 0 || strcmp(tok[pos], "-") == 0)) {
        const char *op = tok[pos++];
        char *w = parse_mul();
        char *r = arith(v, op, w);
        free(v); free(w);
        v = r;
    }
    return v;
}

static char *parse_cmp(void)
{
    char *v = parse_add();
    while (pos < ntok && (strcmp(tok[pos], "=") == 0 || strcmp(tok[pos], "!=") == 0 ||
                          strcmp(tok[pos], "<") == 0 || strcmp(tok[pos], "<=") == 0 ||
                          strcmp(tok[pos], ">") == 0 || strcmp(tok[pos], ">=") == 0)) {
        const char *op = tok[pos++];
        char *w = parse_add();
        char *r = compare_vals(v, op, w);
        free(v); free(w);
        v = r;
    }
    return v;
}

static char *parse_and(void)
{
    char *v = parse_cmp();
    while (pos < ntok && strcmp(tok[pos], "&") == 0) {
        char *w, *r;
        pos++;
        w = parse_cmp();
        r = (truthy(v) && truthy(w)) ? dup_val(v) : dup_val("0");
        free(v); free(w);
        v = r;
    }
    return v;
}

static char *parse_or(void)
{
    char *v = parse_and();
    while (pos < ntok && strcmp(tok[pos], "|") == 0) {
        char *w, *r;
        pos++;
        w = parse_and();
        r = truthy(v) ? dup_val(v) : w;
        free(v);
        if (r != w) free(w);
        v = r;
    }
    return v;
}

int main(int argc, char **argv)
{
    int i = 1;
    char *res;
    int status;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    if (argc > 1 && strcmp(argv[1], "--") == 0) i = 2;
    if (i >= argc) {
        cu_error(2, 0, "usage: expr operand...");
        return 2;
    }
    tok = &argv[i];
    ntok = argc - i;
    pos = 0;
    res = parse_or();
    if (pos != ntok) expr_fail("syntax error");
    if (failed) {
        free(res);
        return 2;
    }
    if (printf("%s\n", res) < 0 || (fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        free(res);
        return 2;
    }
    status = truthy(res) ? 0 : 1;
    free(res);
    return status;
}
