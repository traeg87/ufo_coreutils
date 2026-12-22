#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

/* BLAKE2b (RFC 7693). */
struct b2_state {
    uint64_t h[8];
    uint64_t t0, t1;
    unsigned char buf[128];
    size_t buflen;
    size_t outlen;
};

static const uint64_t b2_iv[8] = {
    0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL,
    0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
    0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
    0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};

static const unsigned char b2_sigma[12][16] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
    { 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 },
    { 11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4 },
    { 7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8 },
    { 9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13 },
    { 2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9 },
    { 12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11 },
    { 13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10 },
    { 6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5 },
    { 10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0 },
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
    { 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 }
};

static uint64_t b2_rotr(uint64_t x, unsigned n)
{
    return (x >> n) | (x << (64 - n));
}

static void b2_setup(struct b2_state *s, size_t outlen)
{
    int i;
    memset(s, 0, sizeof *s);
    s->outlen = outlen;
    for (i = 0; i < 8; i++) s->h[i] = b2_iv[i];
    s->h[0] ^= 0x01010000ULL ^ (uint64_t)outlen;
}

static void b2_compress(struct b2_state *s, const unsigned char blk[128], int last)
{
    uint64_t m[16], v[16];
    int i, r;
    for (i = 0; i < 16; i++) {
        m[i] = ((uint64_t)blk[i * 8 + 0]) | ((uint64_t)blk[i * 8 + 1] << 8) |
               ((uint64_t)blk[i * 8 + 2] << 16) | ((uint64_t)blk[i * 8 + 3] << 24) |
               ((uint64_t)blk[i * 8 + 4] << 32) | ((uint64_t)blk[i * 8 + 5] << 40) |
               ((uint64_t)blk[i * 8 + 6] << 48) | ((uint64_t)blk[i * 8 + 7] << 56);
    }
    for (i = 0; i < 8; i++) {
        v[i] = s->h[i];
        v[i + 8] = b2_iv[i];
    }
    v[12] ^= s->t0;
    v[13] ^= s->t1;
    if (last) v[14] = ~v[14];
#define B2G(a, b, c, d, x, y) do { \
    v[a] = v[a] + v[b] + (x); \
    v[d] = b2_rotr(v[d] ^ v[a], 32); \
    v[c] = v[c] + v[d]; \
    v[b] = b2_rotr(v[b] ^ v[c], 24); \
    v[a] = v[a] + v[b] + (y); \
    v[d] = b2_rotr(v[d] ^ v[a], 16); \
    v[c] = v[c] + v[d]; \
    v[b] = b2_rotr(v[b] ^ v[c], 63); \
} while (0)
    for (r = 0; r < 12; r++) {
        const unsigned char *p = b2_sigma[r];
        B2G(0, 4, 8, 12, m[p[0]], m[p[1]]);
        B2G(1, 5, 9, 13, m[p[2]], m[p[3]]);
        B2G(2, 6, 10, 14, m[p[4]], m[p[5]]);
        B2G(3, 7, 11, 15, m[p[6]], m[p[7]]);
        B2G(0, 5, 10, 15, m[p[8]], m[p[9]]);
        B2G(1, 6, 11, 12, m[p[10]], m[p[11]]);
        B2G(2, 7, 8, 13, m[p[12]], m[p[13]]);
        B2G(3, 4, 9, 14, m[p[14]], m[p[15]]);
    }
#undef B2G
    for (i = 0; i < 8; i++) s->h[i] ^= v[i] ^ v[i + 8];
}

static void b2_add_count(struct b2_state *s, uint64_t n)
{
    uint64_t old = s->t0;
    s->t0 += n;
    if (s->t0 < old) s->t1++;
}

static void b2_update(struct b2_state *s, const void *data, size_t len)
{
    const unsigned char *p = data;
    while (len > 0) {
        size_t take = sizeof s->buf - s->buflen;
        if (take > len) take = len;
        memcpy(s->buf + s->buflen, p, take);
        s->buflen += take;
        p += take;
        len -= take;
        if (s->buflen == sizeof s->buf && len > 0) {
            b2_add_count(s, 128);
            b2_compress(s, s->buf, 0);
            s->buflen = 0;
        }
    }
}

static void b2_final(struct b2_state *s, unsigned char *out)
{
    int i;
    b2_add_count(s, (uint64_t)s->buflen);
    memset(s->buf + s->buflen, 0, sizeof s->buf - s->buflen);
    b2_compress(s, s->buf, 1);
    for (i = 0; i < 8; i++) {
        int j;
        for (j = 0; j < 8; j++)
            out[i * 8 + j] = (unsigned char)(s->h[i] >> (8 * j));
    }
    (void)out;
}

static void digest_fd(int fd, size_t outlen, unsigned char *out, int *err)
{
    struct b2_state s;
    unsigned char buf[65536];
    b2_setup(&s, outlen);
    for (;;) {
        ssize_t n = read(fd, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            *err = 1;
            break;
        }
        if (n == 0) break;
        b2_update(&s, buf, (size_t)n);
    }
    b2_final(&s, out);
}

static void hexstr(const unsigned char *d, size_t n, char *out)
{
    static const char h[] = "0123456789abcdef";
    size_t i;
    for (i = 0; i < n; i++) {
        out[i * 2] = h[d[i] >> 4];
        out[i * 2 + 1] = h[d[i] & 15];
    }
    out[n * 2] = '\0';
}

static int hash_path(const char *path, size_t outlen, char *hexout)
{
    int fd, err = 0;
    unsigned char d[64];
    if (!path || strcmp(path, "-") == 0) {
        digest_fd(STDIN_FILENO, outlen, d, &err);
        if (err) { cu_error(0, errno, "read error"); return -1; }
    } else {
        fd = open(path, O_RDONLY);
        if (fd < 0) { cu_error(0, errno, "%s", path); return -1; }
        digest_fd(fd, outlen, d, &err);
        close(fd);
        if (err) { cu_error(0, errno, "%s", path); return -1; }
    }
    hexstr(d, outlen, hexout);
    return 0;
}

static int valid_hex_len(size_t n)
{
    return n >= 2 && n <= 128 && (n % 2) == 0;
}

static int check_stream(FILE *fp, const char *name, int zero, int quiet,
                        int status_only, int ignore_missing, int *badfmt,
                        int *proper)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int failed = 0;
    int delim = zero ? '\0' : '\n';
    while ((n = getdelim(&line, &cap, delim, fp)) >= 0) {
        char *p = line, *hstart, *fname = NULL, *hend;
        size_t hlen;
        char got[129];
        if (n > 0 && line[n - 1] == (char)delim) line[--n] = '\0';
        if (n > 0 && line[n - 1] == '\r') line[--n] = '\0';
        if (strncmp(p, "BLAKE2b (", 9) == 0) {
            char *rp = strstr(p + 9, ") = ");
            if (!rp) { (*badfmt)++; continue; }
            *rp = '\0';
            fname = p + 9;
            hstart = rp + 4;
            hend = hstart + strlen(hstart);
            while (hend > hstart && (hend[-1] == ' ' || hend[-1] == '\t')) hend--;
            hlen = (size_t)(hend - hstart);
            if (!valid_hex_len(hlen)) { (*badfmt)++; continue; }
        } else {
            hstart = p;
            while (*p && strchr("0123456789abcdefABCDEF", *p)) p++;
            hlen = (size_t)(p - hstart);
            if (!valid_hex_len(hlen)) { (*badfmt)++; continue; }
            if (*p != ' ' && *p != '\t') { (*badfmt)++; continue; }
            while (*p == ' ' || *p == '\t') p++;
            if (*p == '*' || *p == ' ') p++;
            while (*p == ' ' || *p == '\t') p++;
            if (!*p) { (*badfmt)++; continue; }
            fname = p;
        }
        (*proper)++;
        if (ignore_missing) {
            if (strcmp(fname, "-") != 0 && access(fname, F_OK) != 0) continue;
        }
        if (hash_path(fname, hlen / 2, got) != 0) {
            failed = 1;
            if (!status_only) printf("%s: FAILED open or read\n", fname);
        } else if (strncasecmp(hstart, got, hlen) != 0) {
            failed = 1;
            if (!status_only) printf("%s: FAILED\n", fname);
        } else if (!status_only && !quiet) {
            printf("%s: OK%c", fname, zero ? '\0' : '\n');
        }
    }
    free(line);
    if (ferror(fp)) { cu_error(0, errno, "read error"); failed = 1; }
    (void)name;
    return failed;
}

int main(int argc, char **argv)
{
    int opt, binary = 0, check = 0, tag = 0, zero = 0;
    int quiet = 0, status_only = 0, ignore_missing = 0, warn = 0, strict = 0;
    long length_bits = 0;
    size_t outlen = 64;
    int status = 0, i;
    int nfiles = 0;
    const char **files;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "bcl:tTzMQSXW")) != -1) {
        switch (opt) {
        case 'b': binary = 1; break;
        case 'c': check = 1; break;
        case 'l': {
            char *end = NULL;
            errno = 0;
            length_bits = strtol(optarg, &end, 10);
            if (errno || !end || *end != '\0' || length_bits < 0) {
                cu_error(0, 0, "invalid length: '%s'", optarg);
                return 1;
            }
            break;
        }
        case 't': binary = 0; break;
        case 'T': tag = 1; break;
        case 'z': zero = 1; break;
        case 'M': ignore_missing = 1; break;
        case 'Q': quiet = 1; break;
        case 'S': status_only = 1; break;
        case 'X': strict = 1; break;
        case 'W': warn = 1; break;
        default: return 1;
        }
    }
    if (length_bits == 0) length_bits = 512;
    if (length_bits > 512) {
        cu_error(0, 0, "maximum digest length for 'BLAKE2b' is 512 bits");
        return 1;
    }
    if (length_bits % 8 != 0) {
        cu_error(0, 0, "length is not a multiple of 8");
        return 1;
    }
    outlen = (size_t)length_bits / 8;
    if (!check && (ignore_missing || quiet || status_only)) {
        cu_error(0, 0, "options --ignore-missing, --quiet, and --status are meaningful only when verifying checksums");
        return 1;
    }
    files = cu_xmalloc((size_t)(argc > 1 ? argc : 1) * sizeof *files);
    for (i = optind; i < argc; i++) files[nfiles++] = argv[i];

    if (check) {
        int total_badfmt = 0, total_proper = 0, any_fail = 0;
        if (nfiles == 0) {
            any_fail |= check_stream(stdin, "standard input", zero, quiet,
                                     status_only, ignore_missing,
                                     &total_badfmt, &total_proper);
        } else {
            for (i = 0; i < nfiles; i++) {
                FILE *fp = strcmp(files[i], "-") == 0 ? stdin : fopen(files[i], "r");
                if (!fp) {
                    cu_error(0, errno, "%s", files[i]);
                    any_fail = 1;
                    continue;
                }
                any_fail |= check_stream(fp, files[i], zero, quiet,
                                         status_only, ignore_missing,
                                         &total_badfmt, &total_proper);
                if (fp != stdin) fclose(fp);
            }
        }
        if (total_badfmt > 0) {
            any_fail = 1;
            if (warn || strict)
                cu_error(0, 0, "WARNING: %d line(s) are improperly formatted", total_badfmt);
        }
        if (total_proper == 0 && !status_only) {
            cu_error(0, 0, "no properly formatted checksum lines found");
            any_fail = 1;
        }
        status = any_fail ? 1 : 0;
    } else if (nfiles == 0) {
        char hx[129];
        if (hash_path(NULL, outlen, hx) != 0) status = 1;
        else if (tag) printf("BLAKE2b (-) = %s%c", hx, zero ? '\0' : '\n');
        else printf("%s %c-%c", hx, binary ? '*' : ' ', zero ? '\0' : '\n');
    } else {
        for (i = 0; i < nfiles; i++) {
            char hx[129];
            const char *nm = strcmp(files[i], "-") == 0 ? "-" : files[i];
            if (hash_path(files[i], outlen, hx) != 0) { status = 1; continue; }
            if (tag) printf("BLAKE2b (%s) = %s%c", nm, hx, zero ? '\0' : '\n');
            else printf("%s %c%s%c", hx, binary ? '*' : ' ', nm, zero ? '\0' : '\n');
        }
    }
    free(files);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
