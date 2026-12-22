#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int opt_lcase, opt_ucase, opt_swab, opt_notrunc, opt_noerror, opt_sync;
static int opt_excl, opt_nocreat, opt_block, opt_unblock;
static int opt_ascii, opt_ebcdic, opt_ibm;
static int opt_skip_bytes, opt_count_bytes, opt_seek_bytes, opt_fullblock;
static int opt_append, opt_status_none, opt_status_noxfer;
static unsigned long long ibs = 512, obs = 512, cbs = 0, count_blocks = 0;
static int have_count = 0;

static const unsigned char a2e_037[256] = {
    0x00, 0x01, 0x02, 0x03, 0x37, 0x2d, 0x2e, 0x2f, 0x16, 0x05, 0x25, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x3c, 0x3d, 0x32, 0x26, 0x18, 0x19, 0x3f, 0x27, 0x1c, 0x1d, 0x1e, 0x1f,
    0x40, 0x5a, 0x7f, 0x7b, 0x5b, 0x6c, 0x50, 0x7d, 0x4d, 0x5d, 0x5c, 0x4e, 0x6b, 0x60, 0x4b, 0x61,
    0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0x7a, 0x5e, 0x4c, 0x7e, 0x6e, 0x6f,
    0x7c, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6,
    0xd7, 0xd8, 0xd9, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xba, 0xe0, 0xbb, 0xb0, 0x6d,
    0x79, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96,
    0x97, 0x98, 0x99, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xc0, 0x4f, 0xd0, 0xa1, 0x07,
    0x20, 0x21, 0x22, 0x23, 0x24, 0x15, 0x06, 0x17, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x09, 0x0a, 0x1b,
    0x30, 0x31, 0x1a, 0x33, 0x34, 0x35, 0x36, 0x08, 0x38, 0x39, 0x3a, 0x3b, 0x04, 0x14, 0x3e, 0xff,
    0x41, 0xaa, 0x4a, 0xb1, 0x9f, 0xb2, 0x6a, 0xb5, 0xbd, 0xb4, 0x9a, 0x8a, 0x5f, 0xca, 0xaf, 0xbc,
    0x90, 0x8f, 0xea, 0xfa, 0xbe, 0xa0, 0xb6, 0xb3, 0x9d, 0xda, 0x9b, 0x8b, 0xb7, 0xb8, 0xb9, 0xab,
    0x64, 0x65, 0x62, 0x66, 0x63, 0x67, 0x9e, 0x68, 0x74, 0x71, 0x72, 0x73, 0x78, 0x75, 0x76, 0x77,
    0xac, 0x69, 0xed, 0xee, 0xeb, 0xef, 0xec, 0xbf, 0x80, 0xfd, 0xfe, 0xfb, 0xfc, 0xad, 0xae, 0x59,
    0x44, 0x45, 0x42, 0x46, 0x43, 0x47, 0x9c, 0x48, 0x54, 0x51, 0x52, 0x53, 0x58, 0x55, 0x56, 0x57,
    0x8c, 0x49, 0xcd, 0xce, 0xcb, 0xcf, 0xcc, 0xe1, 0x70, 0xdd, 0xde, 0xdb, 0xdc, 0x8d, 0x8e, 0xdf,
};
static const unsigned char e2a_037[256] = {
    0x00, 0x01, 0x02, 0x03, 0x9c, 0x09, 0x86, 0x7f, 0x97, 0x8d, 0x8e, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x9d, 0x85, 0x08, 0x87, 0x18, 0x19, 0x92, 0x8f, 0x1c, 0x1d, 0x1e, 0x1f,
    0x80, 0x81, 0x82, 0x83, 0x84, 0x0a, 0x17, 0x1b, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x05, 0x06, 0x07,
    0x90, 0x91, 0x16, 0x93, 0x94, 0x95, 0x96, 0x04, 0x98, 0x99, 0x9a, 0x9b, 0x14, 0x15, 0x9e, 0x1a,
    0x20, 0xa0, 0xe2, 0xe4, 0xe0, 0xe1, 0xe3, 0xe5, 0xe7, 0xf1, 0xa2, 0x2e, 0x3c, 0x28, 0x2b, 0x7c,
    0x26, 0xe9, 0xea, 0xeb, 0xe8, 0xed, 0xee, 0xef, 0xec, 0xdf, 0x21, 0x24, 0x2a, 0x29, 0x3b, 0xac,
    0x2d, 0x2f, 0xc2, 0xc4, 0xc0, 0xc1, 0xc3, 0xc5, 0xc7, 0xd1, 0xa6, 0x2c, 0x25, 0x5f, 0x3e, 0x3f,
    0xf8, 0xc9, 0xca, 0xcb, 0xc8, 0xcd, 0xce, 0xcf, 0xcc, 0x60, 0x3a, 0x23, 0x40, 0x27, 0x3d, 0x22,
    0xd8, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0xab, 0xbb, 0xf0, 0xfd, 0xfe, 0xb1,
    0xb0, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 0x70, 0x71, 0x72, 0xaa, 0xba, 0xe6, 0xb8, 0xc6, 0xa4,
    0xb5, 0x7e, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0xa1, 0xbf, 0xd0, 0xdd, 0xde, 0xae,
    0x5e, 0xa3, 0xa5, 0xb7, 0xa9, 0xa7, 0xb6, 0xbc, 0xbd, 0xbe, 0x5b, 0x5d, 0xaf, 0xa8, 0xb4, 0xd7,
    0x7b, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0xad, 0xf4, 0xf6, 0xf2, 0xf3, 0xf5,
    0x7d, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51, 0x52, 0xb9, 0xfb, 0xfc, 0xf9, 0xfa, 0xff,
    0x5c, 0xf7, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0xb2, 0xd4, 0xd6, 0xd2, 0xd3, 0xd5,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0xb3, 0xdb, 0xdc, 0xd9, 0xda, 0x9f,
};
static const unsigned char a2e_500[256] = {
    0x00, 0x01, 0x02, 0x03, 0x37, 0x2d, 0x2e, 0x2f, 0x16, 0x05, 0x25, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x3c, 0x3d, 0x32, 0x26, 0x18, 0x19, 0x3f, 0x27, 0x1c, 0x1d, 0x1e, 0x1f,
    0x40, 0x4f, 0x7f, 0x7b, 0x5b, 0x6c, 0x50, 0x7d, 0x4d, 0x5d, 0x5c, 0x4e, 0x6b, 0x60, 0x4b, 0x61,
    0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0x7a, 0x5e, 0x4c, 0x7e, 0x6e, 0x6f,
    0x7c, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6,
    0xd7, 0xd8, 0xd9, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0x4a, 0xe0, 0x5a, 0x5f, 0x6d,
    0x79, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96,
    0x97, 0x98, 0x99, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xc0, 0xbb, 0xd0, 0xa1, 0x07,
    0x20, 0x21, 0x22, 0x23, 0x24, 0x15, 0x06, 0x17, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x09, 0x0a, 0x1b,
    0x30, 0x31, 0x1a, 0x33, 0x34, 0x35, 0x36, 0x08, 0x38, 0x39, 0x3a, 0x3b, 0x04, 0x14, 0x3e, 0xff,
    0x41, 0xaa, 0xb0, 0xb1, 0x9f, 0xb2, 0x6a, 0xb5, 0xbd, 0xb4, 0x9a, 0x8a, 0xba, 0xca, 0xaf, 0xbc,
    0x90, 0x8f, 0xea, 0xfa, 0xbe, 0xa0, 0xb6, 0xb3, 0x9d, 0xda, 0x9b, 0x8b, 0xb7, 0xb8, 0xb9, 0xab,
    0x64, 0x65, 0x62, 0x66, 0x63, 0x67, 0x9e, 0x68, 0x74, 0x71, 0x72, 0x73, 0x78, 0x75, 0x76, 0x77,
    0xac, 0x69, 0xed, 0xee, 0xeb, 0xef, 0xec, 0xbf, 0x80, 0xfd, 0xfe, 0xfb, 0xfc, 0xad, 0xae, 0x59,
    0x44, 0x45, 0x42, 0x46, 0x43, 0x47, 0x9c, 0x48, 0x54, 0x51, 0x52, 0x53, 0x58, 0x55, 0x56, 0x57,
    0x8c, 0x49, 0xcd, 0xce, 0xcb, 0xcf, 0xcc, 0xe1, 0x70, 0xdd, 0xde, 0xdb, 0xdc, 0x8d, 0x8e, 0xdf,
};

static int parse_num(const char *s, unsigned long long *out)
{
    char *end;
    unsigned long long v;
    if (!s || !*s) return -1;
    if (*s < '0' || *s > '9') return -1;
    errno = 0;
    v = strtoull(s, &end, 10);
    if (errno || end == s) return -1;
    if (*end) {
        unsigned long long mult;
        switch (*end) {
        case 'b': mult = 512ULL; break;
        case 'c': mult = 1; break;
        case 'k': case 'K': mult = 1024ULL; break;
        case 'm': case 'M': mult = 1024ULL * 1024ULL; break;
        case 'w': mult = 2ULL; break;
        default: return -1;
        }
        if (mult != 1 && v > ULLONG_MAX / mult) return -1;
        v *= mult;
        end++;
        if (*end) return -1;
    }
    *out = v;
    return 0;
}

static int parse_flag_list(const char *s, int is_out)
{
    char *copy = cu_xstrdup(s);
    char *p = copy;
    int rc = 0;
    while (*p) {
        char *comma = strchr(p, ',');
        if (comma) *comma = '\0';
        if (!is_out) {
            if (strcmp(p, "skip_bytes") == 0) opt_skip_bytes = 1;
            else if (strcmp(p, "count_bytes") == 0) opt_count_bytes = 1;
            else if (strcmp(p, "fullblock") == 0) opt_fullblock = 1;
            else if (strcmp(p, "direct") == 0 || strcmp(p, "nonblock") == 0 ||
                     strcmp(p, "noatime") == 0 || strcmp(p, "nocache") == 0 ||
                     strcmp(p, "noctty") == 0 || strcmp(p, "nofollow") == 0 ||
                     strcmp(p, "binary") == 0 || strcmp(p, "text") == 0) {
                /* accepted for compatibility */
            } else {
                cu_error(0, 0, "invalid input flag '%s'", p);
                rc = -1;
            }
        } else {
            if (strcmp(p, "append") == 0) opt_append = 1;
            else if (strcmp(p, "seek_bytes") == 0) opt_seek_bytes = 1;
            else if (strcmp(p, "notrunc") == 0) opt_notrunc = 1;
            else if (strcmp(p, "nocreat") == 0) opt_nocreat = 1;
            else if (strcmp(p, "excl") == 0) opt_excl = 1;
            else if (strcmp(p, "direct") == 0 || strcmp(p, "nonblock") == 0 ||
                     strcmp(p, "noatime") == 0 || strcmp(p, "nocache") == 0 ||
                     strcmp(p, "sync") == 0 || strcmp(p, "dsync") == 0) {
                /* accepted for compatibility */
            } else {
                cu_error(0, 0, "invalid output flag '%s'", p);
                rc = -1;
            }
        }
        if (!comma) break;
        p = comma + 1;
    }
    free(copy);
    return rc;
}

static int parse_status(const char *s)
{
    if (strcmp(s, "none") == 0) { opt_status_none = 1; return 0; }
    if (strcmp(s, "noxfer") == 0) { opt_status_noxfer = 1; return 0; }
    if (strcmp(s, "progress") == 0) return 0;
    cu_error(0, 0, "invalid status '%s'", s);
    return -1;
}

static int parse_conv(const char *s)
{
    char *copy = cu_xstrdup(s);
    char *p = copy;
    int rc = 0;
    while (*p) {
        char *comma = strchr(p, ',');
        if (comma) *comma = '\0';
        if (strcmp(p, "lcase") == 0) opt_lcase = 1;
        else if (strcmp(p, "ucase") == 0) opt_ucase = 1;
        else if (strcmp(p, "swab") == 0) opt_swab = 1;
        else if (strcmp(p, "notrunc") == 0) opt_notrunc = 1;
        else if (strcmp(p, "noerror") == 0) opt_noerror = 1;
        else if (strcmp(p, "sync") == 0) opt_sync = 1;
        else if (strcmp(p, "excl") == 0) opt_excl = 1;
        else if (strcmp(p, "nocreat") == 0) opt_nocreat = 1;
        else if (strcmp(p, "block") == 0) opt_block = 1;
        else if (strcmp(p, "unblock") == 0) opt_unblock = 1;
        else if (strcmp(p, "ascii") == 0) opt_ascii = 1;
        else if (strcmp(p, "ebcdic") == 0) opt_ebcdic = 1;
        else if (strcmp(p, "ibm") == 0) opt_ibm = 1;
        else {
            cu_error(0, 0, "invalid conversion '%s'", p);
            rc = -1;
        }
        if (!comma) break;
        p = comma + 1;
    }
    free(copy);
    return rc;
}

static int in_full, in_part, out_full, out_part;
static unsigned long long total_out;

static int write_full(int fd, const void *buf, size_t len)
{
    if (cu_write_all(fd, buf, len) < 0) {
        cu_error(0, errno, "write error");
        return -1;
    }
    return 0;
}

/* Record converter state for conv=block / conv=unblock. */
struct conv_state {
    char *rec;
    size_t len;
    int active;
};

static int emit_conv(struct conv_state *cs, int ofd, char *outbuf, size_t *outlen)
{
    char *p = cs->rec;
    size_t n = cs->len;
    (void)outbuf; (void)outlen;
    if (write_full(ofd, p, n) != 0) return -1;
    total_out += n;
    out_full++;
    return 0;
}

static int feed_conv(struct conv_state *cs, int ofd, char *outbuf, size_t *outlen,
                     const char *data, size_t len)
{
    size_t i;
    (void)outbuf; (void)outlen;
    for (i = 0; i < len; i++) {
        char c = data[i];
        if (opt_block) {
            if (c == '\n') {
                while (cs->len < cbs) cs->rec[cs->len++] = ' ';
                if (emit_conv(cs, ofd, outbuf, outlen) != 0) return -1;
                cs->len = 0;
            } else {
                if (cs->len < cbs) cs->rec[cs->len++] = c;
            }
        } else { /* unblock */
            cs->rec[cs->len++] = c;
            if (cs->len == cbs) {
                while (cs->len > 0 && cs->rec[cs->len - 1] == ' ') cs->len--;
                cs->rec[cs->len++] = '\n';
                if (emit_conv(cs, ofd, outbuf, outlen) != 0) return -1;
                cs->len = 0;
            }
        }
    }
    return 0;
}

static int flush_conv(struct conv_state *cs, int ofd, char *outbuf, size_t *outlen)
{
    if (cs->len == 0) return 0;
    if (opt_block) {
        while (cs->len < cbs) cs->rec[cs->len++] = ' ';
        if (emit_conv(cs, ofd, outbuf, outlen) != 0) return -1;
    } else {
        while (cs->len > 0 && cs->rec[cs->len - 1] == ' ') cs->len--;
        cs->rec[cs->len++] = '\n';
        if (emit_conv(cs, ofd, outbuf, outlen) != 0) return -1;
    }
    cs->len = 0;
    return 0;
}

int main(int argc, char **argv)
{
    const char *in_path = NULL, *out_path = NULL;
    int ifd = STDIN_FILENO, ofd = STDOUT_FILENO;
    int i, status = 0;
    char *inbuf = NULL, *outbuf = NULL;
    unsigned long long skip_blocks = 0, seek_blocks = 0;
    size_t outlen = 0;
    unsigned long long blocks_done = 0;
    struct timespec tstart, tend;
    struct conv_state cs;
    int conv_active;
    int posix;

    cu_init(argv[0]);
    posix = strcmp(cu_profile_name(), "posix") == 0;
    clock_gettime(CLOCK_MONOTONIC, &tstart);
    memset(&cs, 0, sizeof cs);
    for (i = 1; i < argc; i++) {
        char *arg = argv[i];
        char *eq = strchr(arg, '=');
        const char *val;
        size_t klen;
        if (!eq) {
            cu_error(0, 0, "invalid operand '%s'", arg);
            return 1;
        }
        klen = (size_t)(eq - arg);
        val = eq + 1;
#define KEY(name) (klen == strlen(name) && memcmp(arg, name, klen) == 0)
        if (KEY("if")) in_path = val;
        else if (KEY("of")) out_path = val;
        else if (KEY("ibs")) { if (parse_num(val, &ibs) != 0 || ibs == 0) { cu_error(0, 0, "invalid ibs '%s'", val); return 1; } }
        else if (KEY("obs")) { if (parse_num(val, &obs) != 0 || obs == 0) { cu_error(0, 0, "invalid obs '%s'", val); return 1; } }
        else if (KEY("bs")) {
            unsigned long long v;
            if (parse_num(val, &v) != 0 || v == 0) { cu_error(0, 0, "invalid bs '%s'", val); return 1; }
            ibs = obs = v;
        }
        else if (KEY("cbs")) { if (parse_num(val, &cbs) != 0) { cu_error(0, 0, "invalid cbs '%s'", val); return 1; } }
        else if (KEY("count")) { if (parse_num(val, &count_blocks) != 0) { cu_error(0, 0, "invalid count '%s'", val); return 1; } have_count = 1; }
        else if (KEY("skip")) { if (parse_num(val, &skip_blocks) != 0) { cu_error(0, 0, "invalid skip '%s'", val); return 1; } }
        else if (KEY("seek")) { if (parse_num(val, &seek_blocks) != 0) { cu_error(0, 0, "invalid seek '%s'", val); return 1; } }
        else if (KEY("conv")) { if (parse_conv(val) != 0) return 1; }
        else if (KEY("iflag")) {
            if (posix) { cu_error(0, 0, "unknown operand '%s'", arg); return 1; }
            if (parse_flag_list(val, 0) != 0) return 1;
        }
        else if (KEY("oflag")) {
            if (posix) { cu_error(0, 0, "unknown operand '%s'", arg); return 1; }
            if (parse_flag_list(val, 1) != 0) return 1;
        }
        else if (KEY("status")) {
            if (posix) { cu_error(0, 0, "unknown operand '%s'", arg); return 1; }
            if (parse_status(val) != 0) return 1;
        }
        else if (KEY("files")) {
            if (posix) { cu_error(0, 0, "unknown operand '%s'", arg); return 1; }
            /* not implemented; ignore target count */
        }
        else { cu_error(0, 0, "unknown operand '%s'", arg); return 1; }
#undef KEY
    }
    (void)status;
    if ((opt_block && opt_unblock) || ((opt_block || opt_unblock) && cbs == 0)) {
        cu_error(0, 0, "conv=block/unblock requires cbs and are mutually exclusive");
        return 1;
    }
    if (ibs > (unsigned long long)SIZE_MAX || obs > (unsigned long long)SIZE_MAX) {
        cu_error(0, 0, "block size too large");
        return 1;
    }
    if (cbs > (unsigned long long)SIZE_MAX - 2) {
        cu_error(0, 0, "cbs too large");
        return 1;
    }
    if (opt_lcase && opt_ucase) {
        cu_error(0, 0, "conv=lcase and conv=ucase are mutually exclusive");
        return 1;
    }
    if ((opt_ascii + opt_ebcdic + opt_ibm) > 1) {
        cu_error(0, 0, "conv=ascii, conv=ebcdic and conv=ibm are mutually exclusive");
        return 1;
    }
    if (in_path) {
        ifd = open(in_path, O_RDONLY);
        if (ifd < 0) { cu_error(1, errno, "%s", in_path); return 1; }
    }
    if (out_path) {
        int flags = O_WRONLY;
        if (!opt_nocreat) flags |= O_CREAT;
        if (!opt_notrunc) flags |= O_TRUNC;
        if (opt_excl) flags |= O_EXCL;
        if (opt_append) flags |= O_APPEND;
        ofd = open(out_path, flags, 0666);
        if (ofd < 0) { cu_error(1, errno, "%s", out_path); return 1; }
    }
    if (seek_blocks > 0) {
        off_t off;
        if (seek_blocks > (unsigned long long)LLONG_MAX / obs) {
            cu_error(1, 0, "seek offset too large");
            return 1;
        }
        if (opt_seek_bytes) off = (off_t)seek_blocks;
        else off = (off_t)(seek_blocks * (unsigned long long)obs);
        if (lseek(ofd, off, SEEK_SET) < 0) {
            cu_error(1, errno, "cannot seek output");
            return 1;
        }
    }
    inbuf = cu_xmalloc((size_t)ibs);
    outbuf = cu_xmalloc((size_t)obs);
    conv_active = opt_block || opt_unblock;
    if (conv_active) cs.rec = cu_xmalloc((size_t)cbs + 2);

    /* Skip input blocks or bytes. On a regular file, seek instead of reading. */
    {
        unsigned long long left = skip_blocks;
        if (left > 0) {
            int seeked = 0;
            if (left <= (unsigned long long)LLONG_MAX) {
                unsigned long long amount = left;
                struct stat st;
                off_t off;
                if (!opt_skip_bytes) {
                    if (left <= (unsigned long long)LLONG_MAX / ibs)
                        amount = left * (unsigned long long)ibs;
                    else
                        amount = (unsigned long long)LLONG_MAX;
                }
                if (amount <= (unsigned long long)LLONG_MAX &&
                    fstat(ifd, &st) == 0 && S_ISREG(st.st_mode)) {
                    off = (off_t)amount;
                    if ((unsigned long long)off == amount && lseek(ifd, off, SEEK_CUR) >= 0) {
                        seeked = 1;
                        left = 0;
                    }
                }
            }
            if (!seeked) {
        while (left > 0) {
            size_t want = (size_t)ibs;
            ssize_t n;
            if (opt_skip_bytes && left < (unsigned long long)want) want = (size_t)left;
            n = read(ifd, inbuf, want);
            if (n < 0) {
                if (errno == EINTR) continue;
                cu_error(1, errno, "read error");
                return 1;
            }
            if (n == 0) break;
            if (opt_skip_bytes) left -= (unsigned long long)n;
            else left--;
        }
            }
        }
    }

    for (;;) {
        ssize_t n;
        int read_err = 0;
        size_t want = (size_t)ibs;
        if (have_count) {
            if (!opt_count_bytes && blocks_done >= count_blocks) break;
            if (opt_count_bytes) {
                if (count_blocks == 0) break;
                if (count_blocks < (unsigned long long)want) want = (size_t)count_blocks;
            }
        }
        if (opt_fullblock) {
            size_t got = 0;
            while (got < want) {
                ssize_t r = read(ifd, inbuf + got, want - got);
                if (r < 0) {
                    if (errno == EINTR) continue;
                    cu_error(0, errno, "read error");
                    if (!opt_noerror) { status = 1; }
                    read_err = 1;
                    break;
                }
                if (r == 0) break;
                got += (size_t)r;
            }
            if (status) break;
            if (got == 0 && read_err) {
                memset(inbuf, 0, want);
                n = (ssize_t)want;
            } else {
                n = (ssize_t)got;
            }
        } else {
            n = read(ifd, inbuf, want);
        }
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            if (!opt_noerror) { status = 1; break; }
            read_err = 1;
            n = 0;
        } else if (n == 0) {
            break;
        }
        if (opt_count_bytes) count_blocks -= (unsigned long long)n;
        else blocks_done++;
        if (n == (ssize_t)ibs) in_full++;
        else in_part++;
        if (opt_lcase || opt_ucase) {
            ssize_t k;
            for (k = 0; k < n; k++) {
                unsigned char c = (unsigned char)inbuf[k];
                inbuf[k] = (char)(opt_lcase ? tolower(c) : toupper(c));
            }
        }
        if (opt_swab) {
            ssize_t k;
            for (k = 0; k + 1 < n; k += 2) {
                char t = inbuf[k];
                inbuf[k] = inbuf[k + 1];
                inbuf[k + 1] = t;
            }
        }
        if (opt_ascii || opt_ebcdic || opt_ibm) {
            ssize_t k;
            for (k = 0; k < n; k++) {
                unsigned char c = (unsigned char)inbuf[k];
                if (opt_ascii) inbuf[k] = (char)e2a_037[c];
                else if (opt_ibm) inbuf[k] = (char)a2e_500[c];
                else inbuf[k] = (char)a2e_037[c];
            }
        }
        if (opt_sync && n < (ssize_t)ibs) {
            memset(inbuf + n, 0, (size_t)ibs - (size_t)n);
            n = (ssize_t)ibs;
        }
        if (read_err) {
            memset(inbuf, 0, (size_t)ibs);
            n = (ssize_t)ibs;
        }
        if (conv_active) {
            if (feed_conv(&cs, ofd, outbuf, &outlen, inbuf, (size_t)n) != 0) { status = 1; break; }
        } else {
            /* Accumulate into obs-sized output blocks. */
            size_t off = 0;
            while (off < (size_t)n) {
                size_t take = (size_t)obs - outlen;
                if (take > (size_t)n - off) take = (size_t)n - off;
                memcpy(outbuf + outlen, inbuf + off, take);
                outlen += take;
                off += take;
                if (outlen == (size_t)obs) {
                    if (write_full(ofd, outbuf, outlen) != 0) { status = 1; break; }
                    total_out += outlen;
                    out_full++;
                    outlen = 0;
                }
            }
            if (status) break;
        }
    }
    if (conv_active && status == 0) {
        if (flush_conv(&cs, ofd, outbuf, &outlen) != 0) status = 1;
    }
    if (outlen > 0 && status == 0) {
        if (write_full(ofd, outbuf, outlen) != 0) status = 1;
        else { total_out += outlen; out_part++; outlen = 0; }
    }
    if (ifd != STDIN_FILENO && close(ifd) != 0) { cu_error(0, errno, "close input"); status = 1; }
    if (ofd != STDOUT_FILENO && close(ofd) != 0) { cu_error(0, errno, "close output"); status = 1; }
    clock_gettime(CLOCK_MONOTONIC, &tend);
    if (!opt_status_none) {
        double sec = (double)(tend.tv_sec - tstart.tv_sec) +
                     (double)(tend.tv_nsec - tstart.tv_nsec) / 1e9;
        double rate;
        const char *unit;
        double shown;
        if (sec <= 0.0) sec = 1e-9;
        rate = (double)total_out / sec;
        if (rate >= 1e9) { unit = "GB/s"; shown = rate / 1e9; }
        else if (rate >= 1e6) { unit = "MB/s"; shown = rate / 1e6; }
        else { unit = "kB/s"; shown = rate / 1e3; }
        if (opt_status_noxfer)
            fprintf(stderr, "%d+%d records in\n%d+%d records out\n",
                    in_full, in_part, out_full, out_part);
        else if (shown == 0.0) fprintf(stderr, "%d+%d records in\n%d+%d records out\n%llu bytes copied, %g s, 0.0 kB/s\n",
                                 in_full, in_part, out_full, out_part, total_out, sec);
        else fprintf(stderr, "%d+%d records in\n%d+%d records out\n%llu bytes copied, %g s, %.3g %s\n",
                     in_full, in_part, out_full, out_part, total_out, sec, shown, unit);
    }
    free(inbuf);
    free(outbuf);
    free(cs.rec);
    return status;
}
