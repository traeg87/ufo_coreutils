#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int opt_lcase, opt_ucase, opt_swab, opt_notrunc, opt_noerror, opt_sync;
static int opt_excl, opt_nocreat, opt_block, opt_unblock;
static unsigned long long ibs = 512, obs = 512, cbs = 0, count_blocks = 0;
static int have_count = 0;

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
        switch (*end) {
        case 'b': v *= 512ULL; break;
        case 'c': break;
        case 'k': case 'K': v *= 1024ULL; break;
        case 'm': case 'M': v *= 1024ULL * 1024ULL; break;
        case 'w': v *= 2ULL; break;
        default: return -1;
        }
        end++;
        if (*end) return -1;
    }
    *out = v;
    return 0;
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
        else if (strcmp(p, "ascii") == 0 || strcmp(p, "ebcdic") == 0 || strcmp(p, "ibm") == 0) {
            cu_error(0, 0, "conversion '%s' is not implemented", p);
            rc = -1;
        } else {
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
    struct conv_state cs;
    int conv_active;

    cu_init(argv[0]);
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
        else if (KEY("files")) { /* not implemented; ignore target count */ }
        else { cu_error(0, 0, "unknown operand '%s'", arg); return 1; }
#undef KEY
    }
    (void)status;
    if ((opt_block && opt_unblock) || ((opt_block || opt_unblock) && cbs == 0)) {
        cu_error(0, 0, "conv=block/unblock requires cbs and are mutually exclusive");
        return 1;
    }
    if (opt_lcase && opt_ucase) {
        cu_error(0, 0, "conv=lcase and conv=ucase are mutually exclusive");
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
        ofd = open(out_path, flags, 0666);
        if (ofd < 0) { cu_error(1, errno, "%s", out_path); return 1; }
    }
    if (seek_blocks > 0) {
        off_t off = (off_t)(seek_blocks * (unsigned long long)obs);
        if (lseek(ofd, off, SEEK_SET) < 0) {
            cu_error(1, errno, "cannot seek output");
            return 1;
        }
    }
    inbuf = cu_xmalloc((size_t)ibs);
    outbuf = cu_xmalloc((size_t)obs);
    conv_active = opt_block || opt_unblock;
    if (conv_active) cs.rec = cu_xmalloc((size_t)cbs + 2);

    /* Skip input blocks. */
    {
        unsigned long long left = skip_blocks;
        while (left > 0) {
            ssize_t n = read(ifd, inbuf, (size_t)ibs);
            if (n < 0) {
                if (errno == EINTR) continue;
                cu_error(1, errno, "read error");
                return 1;
            }
            if (n == 0) break;
            left--;
        }
    }

    for (;;) {
        ssize_t n;
        int read_err = 0;
        if (have_count && blocks_done >= count_blocks) break;
        n = read(ifd, inbuf, (size_t)ibs);
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            if (!opt_noerror) { status = 1; break; }
            read_err = 1;
            n = 0;
        } else if (n == 0) {
            break;
        }
        blocks_done++;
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
    fprintf(stderr, "%d+%d records in\n%d+%d records out\n%llu bytes copied\n",
            in_full, in_part, out_full, out_part, total_out);
    free(inbuf);
    free(outbuf);
    free(cs.rec);
    return status;
}
