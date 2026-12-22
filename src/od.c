#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct otype {
    char kind;
    int size;
    int z;
};

static struct otype *types;
static size_t ntypes, captypes;
static char addr_base = 'o';
static int verbose_flag, status;

static const char *ascii_names[128] = {
    "nul", "soh", "stx", "etx", "eot", "enq", "ack", "bel",
    "bs", "ht", "nl", "vt", "ff", "cr", "so", "si",
    "dle", "dc1", "dc2", "dc3", "dc4", "nak", "syn", "etb",
    "can", "em", "sub", "esc", "fs", "gs", "rs", "us",
    "sp"
};

static int add_type(char kind, int size)
{
    if (kind == 'a' || kind == 'c') {
        if (size == 0) size = 1;
        if (size != 1) return -1;
    } else if (kind == 'f') {
        if (size == 0) size = 8;
        if (size != 4 && size != 8) return -1;
    } else if (kind == 'd' || kind == 'o' || kind == 'u' || kind == 'x') {
        if (size == 0) size = 4;
        if (size != 1 && size != 2 && size != 4 && size != 8) return -1;
    } else {
        return -1;
    }
    if (ntypes == captypes) {
        captypes = captypes ? captypes * 2 : 16;
        types = cu_xrealloc(types, captypes * sizeof *types);
    }
    types[ntypes].kind = kind;
    types[ntypes].size = size;
    types[ntypes].z = 0;
    ntypes++;
    return 0;
}

static int parse_type_string(const char *s)
{
    const char *p = s;
    while (*p) {
        char kind = *p++;
        int size = 0;
        if (!strchr("acdfoux", kind)) return -1;
        if (*p >= '0' && *p <= '9') {
            while (*p >= '0' && *p <= '9') {
                int d = *p - '0';
                if (size > (INT_MAX - d) / 10) return -1;
                size = size * 10 + d;
                p++;
            }
        }
        if (add_type(kind, size) != 0) return -1;
        if (*p == 'z') { types[ntypes - 1].z = 1; p++; }
    }
    return 0;
}

static int parse_count(const char *s, unsigned long long *out)
{
    char *end;
    unsigned long long v;
    if (!s || !*s || *s == '-' || *s == '+') return -1;
    errno = 0;
    v = strtoull(s, &end, 0);
    if (errno || end == s) return -1;
    if (*end == 'b' || *end == 'B') {
        if (v > ULLONG_MAX / 512ULL) return -1;
        v *= 512ULL; end++;
    } else if (*end == 'k' || *end == 'K') {
        if (v > ULLONG_MAX / 1024ULL) return -1;
        v *= 1024ULL; end++;
    } else if (*end == 'm' || *end == 'M') {
        if (v > ULLONG_MAX / (1024ULL * 1024ULL)) return -1;
        v *= 1024ULL * 1024ULL; end++;
    }
    if (*end != '\0') return -1;
    *out = v;
    return 0;
}

static int parse_legacy_offset(const char *s, unsigned long long *out)
{
    int decimal = 0, blocks = 0;
    size_t len;
    unsigned long long v = 0, base;
    size_t i;

    if (*s == '+') s++;
    len = strlen(s);
    if (len == 0) return -1;
    if (s[len - 1] == 'b') { blocks = 1; len--; }
    if (len > 0 && s[len - 1] == '.') { decimal = 1; len--; }
    if (len == 0) return -1;
    base = decimal ? 10ULL : 8ULL;
    for (i = 0; i < len; i++) {
        unsigned d;
        if (s[i] < '0' || s[i] > '9' || (unsigned)(s[i] - '0') >= base)
            return -1;
        d = (unsigned)(s[i] - '0');
        if (v > (ULLONG_MAX - d) / base) return -1;
        v = v * base + d;
    }
    if (blocks) {
        if (v > ULLONG_MAX / 512ULL) return -1;
        v *= 512ULL;
    }
    *out = v;
    return 0;
}

static void print_addr(unsigned long long addr, int width, int blank)
{
    if (addr_base == 'n') return;
    if (blank) {
        int i;
        for (i = 0; i < width; i++) putchar(' ');
        return;
    }
    switch (addr_base) {
    case 'd': printf("%0*llu", width, addr); break;
    case 'x': printf("%0*llx", width, addr); break;
    default: printf("%0*llo", width, addr); break;
    }
}

static int addr_width(void)
{
    if (addr_base == 'x') return 6;
    return 7;
}

static uint64_t load_uint(const unsigned char *p, size_t size)
{
    switch (size) {
    case 1: { uint8_t x; memcpy(&x, p, 1); return x; }
    case 2: { uint16_t x; memcpy(&x, p, 2); return x; }
    case 4: { uint32_t x; memcpy(&x, p, 4); return x; }
    default: { uint64_t x; memcpy(&x, p, 8); return x; }
    }
}

static int normal_field_width(const struct otype *t)
{
    static const int uw[4] = { 3, 5, 10, 20 };
    static const int dw[4] = { 4, 6, 11, 20 };
    int idx = t->size == 1 ? 0 : t->size == 2 ? 1 : t->size == 4 ? 2 : 3;
    if (t->kind == 'c' || t->kind == 'a') return 4;
    if (t->kind == 'f') return t->size == 4 ? 16 : 25;
    if (t->kind == 'x') return 1 + 2 * t->size;
    if (t->kind == 'o') return 1 + (8 * t->size + 2) / 3;
    if (t->kind == 'u') return 1 + uw[idx];
    return 1 + dw[idx];
}

static void print_field(const struct otype *t, const unsigned char *data, size_t avail,
                        size_t off, int field_w)
{
    unsigned char tmp[8];
    char buf[128];
    memset(tmp, 0, sizeof tmp);
    {
        size_t n = (off < avail) ? (avail - off) : 0;
        if (n > (size_t)t->size) n = (size_t)t->size;
        memcpy(tmp, data + off, n);
    }
    buf[0] = '\0';
    if (t->kind == 'c') {
        unsigned char c = tmp[0];
        const char *esc = NULL;
        switch (c) {
        case '\0': esc = "\\0"; break;
        case '\a': esc = "\\a"; break;
        case '\b': esc = "\\b"; break;
        case '\f': esc = "\\f"; break;
        case '\n': esc = "\\n"; break;
        case '\r': esc = "\\r"; break;
        case '\t': esc = "\\t"; break;
        case '\v': esc = "\\v"; break;
        default: break;
        }
        if (esc) snprintf(buf, sizeof buf, "%3s", esc);
        else if (c >= 0x20 && c < 0x7f) snprintf(buf, sizeof buf, "%3c", c);
        else snprintf(buf, sizeof buf, "%03o", c);
    } else if (t->kind == 'a') {
        unsigned char c = tmp[0] & 0x7f;
        if (c < 32) snprintf(buf, sizeof buf, "%3s", ascii_names[c]);
        else if (c == 32) snprintf(buf, sizeof buf, "%3s", "sp");
        else if (c == 127) snprintf(buf, sizeof buf, "%3s", "del");
        else snprintf(buf, sizeof buf, "%3c", c);
    } else if (t->kind == 'f') {
        if (t->size == 4) {
            float f, back;
            int p;
            memcpy(&f, tmp, 4);
            snprintf(buf, sizeof buf, "%g", (double)f);
            for (p = 1; p <= 9; p++) {
                char candidate[64];
                snprintf(candidate, sizeof candidate, "%.*g", p, (double)f);
                back = strtof(candidate, NULL);
                if (memcmp(&back, &f, sizeof f) == 0) {
                    snprintf(buf, sizeof buf, "%s", candidate);
                    break;
                }
            }
        } else {
            double d, back;
            int p;
            memcpy(&d, tmp, 8);
            snprintf(buf, sizeof buf, "%g", d);
            for (p = 1; p <= 17; p++) {
                char candidate[64];
                snprintf(candidate, sizeof candidate, "%.*g", p, d);
                back = strtod(candidate, NULL);
                if (memcmp(&back, &d, sizeof d) == 0) {
                    snprintf(buf, sizeof buf, "%s", candidate);
                    break;
                }
            }
        }
    } else {
        uint64_t v = load_uint(tmp, (size_t)t->size);
        if (t->kind == 'x') {
            snprintf(buf, sizeof buf, "%0*" PRIx64, 2 * t->size, v);
        } else if (t->kind == 'o') {
            int w = (8 * t->size + 2) / 3;
            snprintf(buf, sizeof buf, "%0*" PRIo64, w, v);
        } else if (t->kind == 'u') {
            static const int widths[4] = { 3, 5, 10, 20 };
            int w = widths[t->size == 1 ? 0 : t->size == 2 ? 1 : t->size == 4 ? 2 : 3];
            snprintf(buf, sizeof buf, "%*" PRIu64, w, v);
        } else {
            int64_t sv;
            static const int widths[4] = { 4, 6, 11, 20 };
            int w = widths[t->size == 1 ? 0 : t->size == 2 ? 1 : t->size == 4 ? 2 : 3];
            sv = (int64_t)v;
            if (t->size < 8) {
                uint64_t signbit = 1ULL << (8 * t->size - 1);
                if (v & signbit) {
                    uint64_t mask = (1ULL << (8 * t->size)) - 1;
                    sv = (int64_t)(v | ~mask);
                }
            }
            snprintf(buf, sizeof buf, "%*" PRId64, w, sv);
        }
    }
    printf(" %*s", field_w - 1, buf);
}

struct reader {
    char **files;
    int nfiles, idx;
    int fd;
    unsigned long long skip;
    unsigned long long limit; /* remaining bytes, ULLONG_MAX = unlimited */
};

static int open_next(struct reader *r)
{
    while (r->idx < r->nfiles) {
        const char *path = r->files[r->idx++];
        if (strcmp(path, "-") == 0) { r->fd = STDIN_FILENO; return 0; }
        r->fd = open(path, O_RDONLY);
        if (r->fd >= 0) return 0;
        cu_error(0, errno, "%s", path);
        status = 1;
    }
    r->fd = -1;
    return -1;
}

static size_t read_block(struct reader *r, unsigned char *buf, size_t bsize)
{
    size_t got = 0;
    while (got < bsize) {
        ssize_t n;
        {
            size_t want = bsize - got;
            if (r->limit == 0) break;
            if (r->limit != (unsigned long long)-1 && r->limit < (unsigned long long)want)
                want = (size_t)r->limit;
            if (r->fd < 0 && open_next(r) != 0) break;
            n = read(r->fd, buf + got, want);
        }
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            status = 1;
            if (r->fd != STDIN_FILENO) close(r->fd);
            r->fd = -1;
            continue;
        }
        if (n == 0) {
            if (r->fd != STDIN_FILENO) close(r->fd);
            r->fd = -1;
            continue;
        }
        got += (size_t)n;
        if (r->limit != (unsigned long long)-1) r->limit -= (unsigned long long)n;
    }
    return got;
}

int main(int argc, char **argv)
{
    int opt;
    unsigned long long skip = 0, limit = (unsigned long long)-1;
    size_t bsize = 16;
    int strings_mode = 0;
    unsigned long long min_str = 3;
    struct reader r;
    unsigned char *block, *prev;
    size_t prevlen = 0, blen, t;
    unsigned long long total = 0;
    int starred = 0, modern_opts = 0;
    size_t nfiles;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "A:j:N:t:w:vaibcdosxfTQ::")) != -1) {
        switch (opt) {
        case 'T': break;
        case 'Q':
            strings_mode = 1;
            if (optarg) {
                if (parse_count(optarg, &min_str) != 0) {
                    cu_error(2, 0, "invalid string length '%s'", optarg);
                    free(types);
                    return 2;
                }
            }
            break;
        case 'A':
            modern_opts = 1;
            if (strlen(optarg) != 1 || !strchr("doxn", optarg[0])) {
                cu_error(2, 0, "invalid address base '%s'", optarg);
                free(types);
                return 2;
            }
            addr_base = optarg[0];
            break;
        case 'j':
            modern_opts = 1;
            if (parse_count(optarg, &skip) != 0) { cu_error(2, 0, "invalid skip '%s'", optarg); free(types); return 2; }
            break;
        case 'N':
            modern_opts = 1;
            if (parse_count(optarg, &limit) != 0) { cu_error(2, 0, "invalid count '%s'", optarg); free(types); return 2; }
            break;
        case 't':
            modern_opts = 1;
            if (parse_type_string(optarg) != 0) { cu_error(2, 0, "invalid type string '%s'", optarg); free(types); return 2; }
            break;
        case 'w': {
            char *ep;
            unsigned long long v;
            errno = 0;
            if (optarg[0] == '-' || optarg[0] == '+' || optarg[0] == '\0') {
                cu_error(2, 0, "invalid width '%s'", optarg);
                free(types);
                return 2;
            }
            v = strtoull(optarg, &ep, 10);
            if (errno || ep == optarg || *ep != '\0' || v < 1 || v > (unsigned long long)SIZE_MAX) {
                cu_error(2, 0, "invalid width '%s'", optarg);
                free(types);
                return 2;
            }
            bsize = (size_t)v;
            break;
        }
        case 'v': modern_opts = 1; verbose_flag = 1; break;
        case 'a': add_type('a', 1); break;
        case 'b': add_type('o', 1); break;
        case 'c': add_type('c', 1); break;
        case 'd': add_type('u', 2); break;
        case 'o': add_type('o', 2); break;
        case 's': add_type('d', 2); break;
        case 'x': add_type('x', 2); break;
        case 'i': add_type('d', 2); break;
        case 'f': add_type('f', 4); break;
        default: free(types); return 1;
        }
    }
    if (strings_mode) {
        size_t fi;
        unsigned long long off = 0;
        char *sbuf = NULL;
        size_t slen = 0, scap = 0;
        int sfd;
        if (ntypes > 0) {
            cu_error(2, 0, "no type may be specified when dumping strings");
            free(types);
            return 2;
        }
        for (fi = 0; fi <= (size_t)(argc - optind); fi++) {
            const char *path = fi < (size_t)(argc - optind) ? argv[optind + (int)fi] : "-";
            if (strcmp(path, "-") == 0) sfd = STDIN_FILENO;
            else {
                sfd = open(path, O_RDONLY);
                if (sfd < 0) { cu_error(0, errno, "%s", path); status = 1; continue; }
            }
            for (;;) {
                unsigned char c;
                ssize_t nr = read(sfd, &c, 1);
                if (nr < 0) {
                    if (errno == EINTR) continue;
                    cu_error(0, errno, "read error");
                    status = 1;
                    break;
                }
                if (nr == 0) break;
                if (c >= 0x20 && c < 0x7f) {
                    if (slen == scap) {
                        scap = scap ? scap * 2 : 128;
                        sbuf = cu_xrealloc(sbuf, scap);
                    }
                    sbuf[slen++] = (char)c;
                } else if (c == 0) {
                    if (slen >= (size_t)min_str) {
                        printf("%07llo ", off - (unsigned long long)slen);
                        fwrite(sbuf, 1, slen, stdout);
                        putchar('\n');
                    }
                    slen = 0;
                } else {
                    slen = 0;
                }
                off++;
            }
            if (sfd != STDIN_FILENO) close(sfd);
        }
        free(sbuf);
        free(types);
        return status;
    }
    if (ntypes == 0) add_type('o', 2);
    nfiles = (size_t)(argc - optind);
    if (!modern_opts && nfiles >= 1 && nfiles <= 2) {
        const char *last = argv[argc - 1];
        if (last[0] == '+' || (nfiles == 2 && isdigit((unsigned char)last[0]))) {
            unsigned long long off;
            if (parse_legacy_offset(last, &off) != 0) {
                cu_error(2, 0, "invalid offset '%s'", last);
                free(types);
                return 2;
            }
            if (skip > ULLONG_MAX - off) {
                cu_error(2, 0, "offset too large");
                free(types);
                return 2;
            }
            skip += off;
            nfiles--;
        }
    }
    if (nfiles == 0) {
        static char *stdin_args[] = { "-", NULL };
        r.files = stdin_args;
        r.nfiles = 1;
    } else {
        r.files = &argv[optind];
        r.nfiles = (int)nfiles;
    }
    block = cu_xmalloc(bsize);
    prev = cu_xmalloc(bsize);
    r.idx = 0;
    r.fd = -1;
    r.skip = skip;
    r.limit = limit;

    /* Skip bytes across input files. */
    while (r.skip > 0) {
        unsigned char *tmp = block;
        size_t want = r.skip < bsize ? (size_t)r.skip : bsize;
        ssize_t nread;
        if (r.fd < 0 && open_next(&r) != 0) break;
        nread = read(r.fd, tmp, want);
        if (nread <= 0) {
            if (nread < 0 && errno == EINTR) continue;
            if (nread < 0) { cu_error(0, errno, "read error"); status = 1; }
            if (r.fd != STDIN_FILENO) close(r.fd);
            r.fd = -1;
            continue;
        }
        r.skip -= (unsigned long long)nread;
    }
    if (r.skip > 0) {
        cu_error(0, 0, "cannot skip past end of input");
        free(block);
        free(prev);
        free(types);
        return 1;
    }
    total = skip;

    for (;;) {
        blen = read_block(&r, block, bsize);
        if (blen == 0) break;
        if (!verbose_flag && prevlen == blen && memcmp(prev, block, blen) == 0) {
            if (!starred) { fputs("*\n", stdout); starred = 1; }
            total += blen;
            continue;
        }
        starred = 0;
        memcpy(prev, block, blen);
        prevlen = blen;
        {
            size_t max_total = 0;
            size_t *nf = cu_xmalloc(ntypes * sizeof *nf);
            for (t = 0; t < ntypes; t++) {
                size_t sz = (size_t)types[t].size;
                size_t n = (bsize + sz - 1) / sz;
                size_t tot = n * (size_t)normal_field_width(&types[t]);
                nf[t] = n;
                if (tot > max_total) max_total = tot;
            }
            for (t = 0; t < ntypes; t++) {
                const struct otype *ty = &types[t];
                size_t off, j = 0;
                size_t nfull = nf[t] ? nf[t] : 1;
                size_t col = (addr_base == 'n' ? 0 : (size_t)addr_width());
                if (t == 0) {
                    if (addr_base != 'n') print_addr(total, addr_width(), 0);
                } else {
                    if (addr_base != 'n') print_addr(total, addr_width(), 1);
                }
                for (off = 0; off < blen; off += (size_t)ty->size, j++) {
                    size_t a = ((j + 1) * max_total + nfull - 1) / nfull;
                    size_t b = (j * max_total + nfull - 1) / nfull;
                    int fw = (int)(a - b);
                    if (fw < normal_field_width(ty)) fw = normal_field_width(ty);
                    print_field(ty, block, blen, off, fw);
                    col += (size_t)fw;
                }
                if (ty->z) {
                    size_t target = (addr_base == 'n' ? 0 : (size_t)addr_width()) + max_total + 2;
                    while (col < target) { putchar(' '); col++; }
                    putchar('>');
                    for (off = 0; off < blen; off++) {
                        unsigned char c = block[off];
                        putchar((c >= 0x20 && c < 0x7f) ? (int)c : '.');
                    }
                    putchar('<');
                }
                putchar('\n');
            }
            free(nf);
        }
        total += blen;
    }
    if (addr_base != 'n') {
        print_addr(total, addr_width(), 0);
        putchar('\n');
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    free(block);
    free(prev);
    free(types);
    return status;
}
