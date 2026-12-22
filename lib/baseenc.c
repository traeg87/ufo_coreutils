#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* codec: 0 = base64 RFC 4648, 1 = base32 RFC 4648. */
static const char b64_alpha[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char b32_alpha[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

static int emit_char(int c, int width, int *col, int *status)
{
    if (putchar(c) == EOF) {
        cu_error(0, errno, "write error");
        *status = 1;
        return -1;
    }
    (*col)++;
    if (width > 0 && *col == width) {
        if (putchar('\n') == EOF) {
            cu_error(0, errno, "write error");
            *status = 1;
            return -1;
        }
        *col = 0;
    }
    return 0;
}

static int encode_stream(FILE *fp, int codec, int width, int *status)
{
    const char *alpha = codec == 0 ? b64_alpha : b32_alpha;
    int bits = codec == 0 ? 6 : 5;
    int group = codec == 0 ? 4 : 8;
    unsigned char buf[65536];
    uint32_t acc = 0;
    int nbits = 0, col = 0, group_pos = 0;
    size_t n;

    while ((n = fread(buf, 1, sizeof buf, fp)) > 0) {
        size_t i;
        for (i = 0; i < n; i++) {
            acc = (acc << 8) | buf[i];
            nbits += 8;
            while (nbits >= bits) {
                int v;
                nbits -= bits;
                v = (int)((acc >> nbits) & ((1u << bits) - 1u));
                if (emit_char(alpha[v], width, &col, status) != 0) return -1;
                group_pos = (group_pos + 1) % group;
            }
        }
    }
    if (ferror(fp)) {
        cu_error(0, errno, "read error");
        *status = 1;
        return -1;
    }
    if (nbits > 0) {
        int v = (int)((acc << (bits - nbits)) & ((1u << bits) - 1u));
        if (emit_char(alpha[v], width, &col, status) != 0) return -1;
        group_pos = (group_pos + 1) % group;
    }
    while (group_pos != 0) {
        if (emit_char('=', width, &col, status) != 0) return -1;
        group_pos = (group_pos + 1) % group;
    }
    if (width > 0 && col > 0) {
        if (putchar('\n') == EOF) {
            cu_error(0, errno, "write error");
            *status = 1;
            return -1;
        }
    }
    return 0;
}

static int valid_remainder(int codec, int gdata)
{
    if (codec == 0) return gdata == 0 || gdata == 2 || gdata == 3;
    return gdata == 0 || gdata == 2 || gdata == 4 || gdata == 5 || gdata == 7;
}

static int decode_error(int *status)
{
    cu_error(0, 0, "invalid input");
    *status = 1;
    return -1;
}

static int flush_out(unsigned char *outbuf, int *outlen, int *status)
{
    if (*outlen > 0) {
        if (fwrite(outbuf, 1, (size_t)*outlen, stdout) != (size_t)*outlen) {
            cu_error(0, errno, "write error");
            *status = 1;
            return -1;
        }
        *outlen = 0;
    }
    return 0;
}

static int trailing_nonzero(uint32_t acc, int nbits)
{
    return nbits > 0 && (acc & ((1u << nbits) - 1u)) != 0;
}

static int decode_stream(FILE *fp, int codec, int ignore_garbage, int *status)
{
    const char *alpha = codec == 0 ? b64_alpha : b32_alpha;
    int bits = codec == 0 ? 6 : 5;
    int group = codec == 0 ? 4 : 8;
    int inv[256];
    unsigned char buf[65536];
    unsigned char outbuf[8];
    int outlen = 0;
    uint32_t acc = 0;
    int nbits = 0, pos = 0, gdata = 0, gpad = 0, in_pad = 0;
    size_t n, i;

    for (i = 0; i < 256; i++) inv[i] = -1;
    for (i = 0; i < (size_t)(1 << bits); i++) inv[(unsigned char)alpha[i]] = (int)i;

    while ((n = fread(buf, 1, sizeof buf, fp)) > 0) {
        for (i = 0; i < n; i++) {
            unsigned char c = buf[i];
            int v;
            if (c == '\n') continue;
            v = inv[c];
            if (c == '=') {
                if (gdata == 0) return decode_error(status);
                in_pad = 1;
                gpad++;
                pos++;
                if (pos == group) {
                    int expected = group - gdata;
                    if (!valid_remainder(codec, gdata) || gpad != expected) {
                        outlen = 0;
                        return decode_error(status);
                    }
                    if (trailing_nonzero(acc, nbits)) {
                        if (codec == 1 && flush_out(outbuf, &outlen, status) != 0)
                            return -1;
                        return decode_error(status);
                    }
                    if (codec == 1 && flush_out(outbuf, &outlen, status) != 0)
                        return -1;
                    acc = 0;
                    nbits = 0;
                    pos = gdata = gpad = in_pad = 0;
                }
                continue;
            }
            if (v < 0) {
                if (ignore_garbage) continue;
                if (codec == 1 && flush_out(outbuf, &outlen, status) != 0)
                    return -1;
                return decode_error(status);
            }
            if (in_pad) {
                outlen = 0;
                return decode_error(status);
            }
            acc = (acc << bits) | (uint32_t)v;
            nbits += bits;
            gdata++;
            pos++;
            while (nbits >= 8) {
                int out;
                nbits -= 8;
                out = (int)((acc >> nbits) & 0xffu);
                if (codec == 1) {
                    if (outlen < (int)sizeof outbuf) outbuf[outlen++] = (unsigned char)out;
                } else if (putchar(out) == EOF) {
                    cu_error(0, errno, "write error");
                    *status = 1;
                    return -1;
                }
            }
            if (pos == group) {
                if (trailing_nonzero(acc, nbits)) {
                    if (codec == 1) outlen = 0;
                    return decode_error(status);
                }
                if (codec == 1 && flush_out(outbuf, &outlen, status) != 0)
                    return -1;
                acc = 0;
                nbits = 0;
                pos = gdata = gpad = in_pad = 0;
            }
        }
    }
    if (ferror(fp)) {
        cu_error(0, errno, "read error");
        *status = 1;
        return -1;
    }
    if (gpad > 0) {
        outlen = 0;
        return decode_error(status);
    }
    if (gdata > 0) {
        if (!valid_remainder(codec, gdata)) {
            outlen = 0;
            return decode_error(status);
        }
        if (trailing_nonzero(acc, nbits)) {
            if (codec == 1 && flush_out(outbuf, &outlen, status) != 0)
                return -1;
            return decode_error(status);
        }
    }
    if (codec == 1 && flush_out(outbuf, &outlen, status) != 0)
        return -1;
    return 0;
}

int cu_baseenc_main(int argc, char **argv, int codec)
{
    int opt, decode = 0, ignore_garbage = 0, width = 76, status = 0;
    FILE *fp = stdin;
    int close_fp = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "diw:")) != -1) {
        switch (opt) {
        case 'd': decode = 1; break;
        case 'i': ignore_garbage = 1; break;
        case 'w': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v < 0 || v > INT_MAX) {
                cu_error(0, 0, "invalid wrap size: '%s'", optarg);
                return 1;
            }
            width = (int)v;
            break;
        }
        default: return 1;
        }
    }
    if (optind < argc) {
        if (optind + 1 < argc) {
            cu_error(0, 0, "extra operand '%s'", argv[optind + 1]);
            return 1;
        }
        if (strcmp(argv[optind], "-") != 0) {
            fp = fopen(argv[optind], "rb");
            if (!fp) {
                cu_error(0, errno, "%s", argv[optind]);
                return 1;
            }
            close_fp = 1;
        }
    }
    if (decode) {
        decode_stream(fp, codec, ignore_garbage, &status);
    } else {
        encode_stream(fp, codec, width, &status);
    }
    if (close_fp && fclose(fp) != 0) {
        cu_error(0, errno, "%s", argv[optind]);
        status = 1;
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
