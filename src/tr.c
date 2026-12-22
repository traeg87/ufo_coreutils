#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct charset {
    unsigned char *v;
    size_t n, cap;
    int present[256];
    int has_pad;
    unsigned char pad_char;
};

static void cs_add(struct charset *cs, unsigned char c)
{
    if (cs->n == cs->cap) {
        cs->cap = cs->cap ? cs->cap * 2 : 64;
        cs->v = cu_xrealloc(cs->v, cs->cap);
    }
    cs->v[cs->n++] = c;
    cs->present[c] = 1;
}

static int class_test(const char *name, size_t len, unsigned char c)
{
#define CLASS(n) (len == sizeof(n) - 1 && memcmp(name, n, len) == 0)
    if (CLASS("alpha")) return isalpha(c) != 0;
    if (CLASS("alnum")) return isalnum(c) != 0;
    if (CLASS("blank")) return c == ' ' || c == '\t';
    if (CLASS("cntrl")) return iscntrl(c) != 0;
    if (CLASS("digit")) return isdigit(c) != 0;
    if (CLASS("graph")) return isgraph(c) != 0;
    if (CLASS("lower")) return islower(c) != 0;
    if (CLASS("print")) return isprint(c) != 0;
    if (CLASS("punct")) return ispunct(c) != 0;
    if (CLASS("space")) return isspace(c) != 0;
    if (CLASS("upper")) return isupper(c) != 0;
    if (CLASS("xdigit")) return isxdigit(c) != 0;
#undef CLASS
    return -1;
}

/* Parse one character (with backslash escapes). *pp updated. */
static unsigned char parse_char(const char **pp)
{
    const char *p = *pp;
    unsigned char c = (unsigned char)*p++;
    if (c == '\\' && *p) {
        c = (unsigned char)*p++;
        switch (c) {
        case 'a': c = '\a'; break;
        case 'b': c = '\b'; break;
        case 'f': c = '\f'; break;
        case 'n': c = '\n'; break;
        case 'r': c = '\r'; break;
        case 't': c = '\t'; break;
        case 'v': c = '\v'; break;
        case '\\': c = '\\'; break;
        default:
            if (c >= '0' && c <= '7') {
                int v = c - '0', k = 0;
                while (k < 2 && *p >= '0' && *p <= '7') {
                    v = v * 8 + (*p - '0');
                    p++;
                    k++;
                }
                c = (unsigned char)(v & 0xff);
            }
            break;
        }
    }
    *pp = p;
    return c;
}

static int parse_set(const char *s, struct charset *cs)
{
    const char *p = s;
    memset(cs, 0, sizeof *cs);
    while (*p) {
        if (p[0] == '[' && p[1] == ':') {
            const char *end = strstr(p + 2, ":]");
            int c;
            if (!end) return -1;
            for (c = 0; c < 256; c++) {
                int r = class_test(p + 2, (size_t)(end - (p + 2)), (unsigned char)c);
                if (r < 0) return -1;
                if (r) cs_add(cs, (unsigned char)c);
            }
            p = end + 2;
        } else if (p[0] == '[' && p[1] == '=' && p[2] != '\0' && p[3] == '=' && p[4] == ']') {
            cs_add(cs, (unsigned char)p[2]);
            p += 5;
        } else if (p[0] == '[') {
            /* Repeat: [c*n] or [c*]. */
            const char *q = p + 1;
            unsigned char c;
            unsigned long long n = 0;
            if (*q == '\0') {
                cs_add(cs, '[');
                p++;
                continue;
            }
            if (*q == '\\') {
                c = parse_char(&q);
            } else {
                c = (unsigned char)*q++;
            }
            if (*q == '*' && (q[1] == ']' || isdigit((unsigned char)q[1]))) {
                q++;
                if (isdigit((unsigned char)*q)) {
                    while (isdigit((unsigned char)*q)) {
                        unsigned d = (unsigned)(*q - '0');
                        if (n > (ULLONG_MAX - d) / 10) return -1;
                        n = n * 10 + d;
                        q++;
                    }
                    if (*q != ']') return -1;
                    q++;
                    if (n > (unsigned long long)SIZE_MAX - cs->n) return -1;
                    while (n-- > 0) cs_add(cs, c);
                } else if (*q == ']') {
                    cs->has_pad = 1;
                    cs->pad_char = c;
                    q++;
                } else return -1;
                p = q;
            } else {
                cs_add(cs, '[');
                p++;
            }
        } else {
            const char *save = p;
            unsigned char c = parse_char(&p);
            if (p[0] == '-' && p[1] != '\0') {
                const char *q = p + 1;
                unsigned char d = parse_char(&q);
                unsigned char x;
                if (c <= d) {
                    for (x = c; ; x++) {
                        cs_add(cs, x);
                        if (x == d) break;
                    }
                    p = q;
                } else {
                    return -1;
                }
            } else {
                cs_add(cs, c);
                (void)save;
            }
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, comp = 0, del = 0, sq = 0, trunc = 0;
    const char *s1, *s2 = NULL;
    struct charset a, b;
    int status = 0;
    int i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "cCdst")) != -1) {
        switch (opt) {
        case 'c':
        case 'C': comp = 1; break;
        case 'd': del = 1; break;
        case 's': sq = 1; break;
        case 't': trunc = 1; break;
        default: return 2;
        }
    }
    setlocale(LC_ALL, "");
    i = optind;
    if (del && sq) {
        if (argc - i != 2) { cu_error(2, 0, "usage: tr -ds [-c] string1 string2"); return 2; }
        s1 = argv[i]; s2 = argv[i + 1];
    } else if (del) {
        if (argc - i != 1) { cu_error(2, 0, "usage: tr -d [-c] string1"); return 2; }
        s1 = argv[i];
    } else if (sq) {
        if (argc - i < 1 || argc - i > 2) { cu_error(2, 0, "usage: tr -s [-c] string1 [string2]"); return 2; }
        s1 = argv[i];
        if (argc - i == 2) s2 = argv[i + 1];
    } else {
        if (argc - i != 2) { cu_error(2, 0, "usage: tr [-cs] string1 string2"); return 2; }
        s1 = argv[i]; s2 = argv[i + 1];
    }

    if (parse_set(s1, &a) != 0) { cu_error(2, 0, "invalid character set '%s'", s1); return 2; }
    memset(&b, 0, sizeof b);
    if (s2 && parse_set(s2, &b) != 0) { cu_error(2, 0, "invalid character set '%s'", s2); return 2; }

    if (!del && s2 != NULL) {
        unsigned char trans[256];
        unsigned char *seq1 = NULL;
        size_t n1 = 0, i2, len2;
        int c;
        for (i = 0; i < 256; i++) trans[i] = (unsigned char)i;
        if (comp) {
            seq1 = cu_xmalloc(256);
            for (i = 0; i < 256; i++)
                if (!a.present[i]) seq1[n1++] = (unsigned char)i;
        } else {
            n1 = a.n;
            seq1 = cu_xmalloc(n1 ? n1 : 1);
            memcpy(seq1, a.v, n1);
        }
        len2 = b.n;
        if (n1 > 0 && len2 == 0) {
            cu_error(2, 0, "string2 must not be empty");
            return 2;
        }
        {
            unsigned char *seq2 = cu_xmalloc(len2 + n1 + 2);
            memcpy(seq2, b.v, len2);
            if (trunc) {
                if (n1 > len2) n1 = len2;
            } else if (b.has_pad) {
                while (len2 < n1) seq2[len2++] = b.pad_char;
            } else if (len2 > 0 && len2 < n1) {
                unsigned char last = seq2[len2 - 1];
                while (len2 < n1) seq2[len2++] = last;
            }
            for (i2 = 0; i2 < n1 && i2 < len2; i2++)
                trans[seq1[i2]] = seq2[i2];
            free(seq2);
        }
        {
            int last = -1;
            int squeeze_set[256];
            memset(squeeze_set, 0, sizeof squeeze_set);
            if (sq) {
                /* With translation, -s squeezes characters in SET2. */
                for (i = 0; i < (int)b.n; i++) squeeze_set[b.v[i]] = 1;
            }
            while ((c = getchar()) != EOF) {
                unsigned char t = trans[(unsigned char)c];
                if (sq && squeeze_set[t] && last == t) continue;
                if (putchar(t) == EOF) { status = 1; break; }
                last = t;
            }
        }
        free(seq1);
    } else {
        int ds[256], ss[256];
        int c, last = -1;
        for (i = 0; i < 256; i++) { ds[i] = 0; ss[i] = 0; }
        if (del) {
            if (comp) { for (i = 0; i < 256; i++) ds[i] = !a.present[i]; }
            else { for (i = 0; i < (int)a.n; i++) ds[a.v[i]] = 1; }
        }
        if (sq) {
            if (del) {
                for (i = 0; i < (int)b.n; i++) ss[b.v[i]] = 1;
            } else if (comp) {
                for (i = 0; i < 256; i++) ss[i] = !a.present[i];
            } else {
                for (i = 0; i < (int)a.n; i++) ss[a.v[i]] = 1;
            }
        }
        while ((c = getchar()) != EOF) {
            unsigned char u = (unsigned char)c;
            if (del && ds[u]) continue;
            if (sq && ss[u] && last == c) continue;
            if (putchar(c) == EOF) { status = 1; break; }
            last = c;
        }
    }
    if (ferror(stdin)) {
        cu_error(0, errno, "read error");
        status = 1;
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    free(a.v);
    free(b.v);
    return status;
}
