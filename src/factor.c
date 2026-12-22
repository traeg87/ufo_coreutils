#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct factors {
    uint64_t *v;
    size_t n, cap;
};

static void add_factor(struct factors *f, uint64_t p)
{
    if (f->n == f->cap) {
        f->cap = f->cap ? f->cap * 2 : 16;
        f->v = cu_xrealloc(f->v, f->cap * sizeof *f->v);
    }
    f->v[f->n++] = p;
}

static uint64_t gcd64(uint64_t a, uint64_t b)
{
    while (b != 0) {
        uint64_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static uint64_t addmod64(uint64_t a, uint64_t b, uint64_t m)
{
    return a >= m - b ? a - (m - b) : a + b;
}

static uint64_t mulmod64(uint64_t a, uint64_t b, uint64_t m)
{
    uint64_t r = 0;
    a %= m;
    b %= m;
    while (b != 0) {
        if (b & 1) r = addmod64(r, a, m);
        b >>= 1;
        if (b != 0) a = addmod64(a, a, m);
    }
    return r;
}

static uint64_t powmod64(uint64_t a, uint64_t e, uint64_t m)
{
    uint64_t r = 1 % m;
    a %= m;
    while (e != 0) {
        if (e & 1) r = mulmod64(r, a, m);
        e >>= 1;
        if (e != 0) a = mulmod64(a, a, m);
    }
    return r;
}

static int is_prime64(uint64_t n)
{
    static const uint64_t small[] = {
        2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37
    };
    static const uint64_t bases[] = {
        2, 325, 9375, 28178, 450775, 9780504, 1795265022
    };
    uint64_t d;
    int s = 0;
    size_t i;

    if (n < 2) return 0;
    for (i = 0; i < sizeof small / sizeof small[0]; i++) {
        if (n == small[i]) return 1;
        if (n % small[i] == 0) return 0;
    }
    d = n - 1;
    while ((d & 1) == 0) { d >>= 1; s++; }
    for (i = 0; i < sizeof bases / sizeof bases[0]; i++) {
        uint64_t a = bases[i] % n;
        uint64_t x;
        int r;
        if (a == 0) continue;
        x = powmod64(a, d, n);
        if (x == 1 || x == n - 1) continue;
        for (r = 1; r < s; r++) {
            x = mulmod64(x, x, n);
            if (x == n - 1) break;
        }
        if (r == s) return 0;
    }
    return 1;
}

static uint64_t pollard64(uint64_t n)
{
    uint64_t c;
    if (n % 2 == 0) return 2;
    if (n % 3 == 0) return 3;
    for (c = 1; c < 1000; c++) {
        uint64_t x = 2, y = 2, d = 1;
        uint64_t steps = 0;
        while (d == 1 && steps < 2000000) {
            uint64_t diff;
            x = addmod64(mulmod64(x, x, n), c % n, n);
            y = addmod64(mulmod64(y, y, n), c % n, n);
            y = addmod64(mulmod64(y, y, n), c % n, n);
            diff = x > y ? x - y : y - x;
            d = gcd64(diff, n);
            steps++;
        }
        if (d > 1 && d < n) return d;
    }
    return n;
}

static void factor_rec(uint64_t n, struct factors *f)
{
    uint64_t d;
    if (n == 1) return;
    if (is_prime64(n)) {
        add_factor(f, n);
        return;
    }
    d = pollard64(n);
    if (d == n) {
        /* Fallback: try a few divisors before giving up. */
        uint64_t p;
        for (p = 5; p <= 100000 && p < n; p += 2) {
            if (n % p == 0) { d = p; break; }
        }
    }
    if (d == n) {
        add_factor(f, n);
        return;
    }
    factor_rec(d, f);
    factor_rec(n / d, f);
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

static int parse_u64(const char *s, uint64_t *out)
{
    uint64_t v = 0;
    const unsigned char *p = (const unsigned char *)s;
    if (*p == '\0') return -1;
    while (*p) {
        unsigned d;
        if (*p < '0' || *p > '9') return -1;
        d = (unsigned)(*p - '0');
        if (v > (UINT64_MAX - d) / 10u) return -1;
        v = v * 10u + d;
        p++;
    }
    *out = v;
    return 0;
}

static void print_factors(uint64_t n, int exponents)
{
    struct factors f = { NULL, 0, 0 };
    size_t i;

    printf("%llu:", (unsigned long long)n);
    if (n > 1) {
        static const uint64_t small[] = {
            2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37
        };
        size_t k;
        for (k = 0; k < sizeof small / sizeof small[0]; k++) {
            while (n % small[k] == 0) {
                add_factor(&f, small[k]);
                n /= small[k];
            }
        }
        if (n > 1) factor_rec(n, &f);
        if (f.n > 1) qsort(f.v, f.n, sizeof *f.v, cmp_u64);
        for (i = 0; i < f.n; ) {
            size_t j = i + 1;
            while (j < f.n && f.v[j] == f.v[i]) j++;
            if (exponents && j - i > 1) {
                printf(" %llu^%zu", (unsigned long long)f.v[i], j - i);
            } else {
                size_t k;
                for (k = i; k < j; k++)
                    printf(" %llu", (unsigned long long)f.v[k]);
            }
            i = j;
        }
    }
    putchar('\n');
    free(f.v);
}

static int process_token(const char *tok, int exponents)
{
    uint64_t n;
    if (parse_u64(tok, &n) != 0) {
        cu_error(0, 0, "'%s' is not a valid positive integer", tok);
        return 1;
    }
    print_factors(n, exponents);
    return 0;
}

int main(int argc, char **argv)
{
    int opt, exponents = 0, status = 0;
    char *tok = NULL;
    size_t len = 0, cap = 0;
    int tcap = 0;
    int i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "h")) != -1) {
        switch (opt) {
        case 'h': exponents = 1; break;
        default: return 1;
        }
    }
    if (optind < argc) {
        for (i = optind; i < argc; i++)
            status |= process_token(argv[i], exponents);
    } else {
        int c;
        while ((c = fgetc(stdin)) != EOF) {
            if (isspace((unsigned char)c)) {
                if (len > 0) {
                    tok[len] = '\0';
                    status |= process_token(tok, exponents);
                    len = 0;
                }
            } else {
                if (len + 1 >= cap) {
                    cap = cap ? cap * 2 : 64;
                    tok = cu_xrealloc(tok, cap);
                }
                tok[len++] = (char)c;
            }
        }
        if (len > 0) {
            tok[len] = '\0';
            status |= process_token(tok, exponents);
        }
        if (ferror(stdin)) {
            cu_error(0, errno, "read error");
            status = 1;
        }
        (void)tcap;
    }
    free(tok);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
