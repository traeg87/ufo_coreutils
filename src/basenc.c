#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum codec {
    C_NONE = -1,
    C_B64,
    C_B64URL,
    C_B32,
    C_B32HEX,
    C_B16,
    C_B2MSB,
    C_B2LSB,
    C_B58,
    C_Z85
};

struct writer {
    long width;
    long col;
    int err;
};

static void wch(struct writer *w, int c)
{
    if (fputc(c, stdout) == EOF) { w->err = 1; return; }
    if (c == '\n') {
        w->col = 0;
        return;
    }
    w->col++;
    if (w->width > 0 && w->col >= w->width) {
        if (fputc('\n', stdout) == EOF) { w->err = 1; return; }
        w->col = 0;
    }
}

static void wfinish(struct writer *w)
{
    if (w->width > 0 && w->col > 0) {
        if (fputc('\n', stdout) == EOF) w->err = 1;
        w->col = 0;
    }
}

static void put_byte(int c, int *err)
{
    if (fputc(c, stdout) == EOF) *err = 1;
}

static const char b64_alpha[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char b64url_alpha[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static const char b32_alpha[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
static const char b32hex_alpha[] = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
static const char b16_alpha[] = "0123456789ABCDEF";
static const char b58_alpha[] =
    "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
static const char z85_alpha[] =
    "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-:+=^!/*?&<>()[]{}@%$#";

static int read_all(FILE *fp, unsigned char **out, size_t *outlen)
{
    unsigned char *buf = NULL;
    size_t len = 0, cap = 0;
    for (;;) {
        size_t n;
        if (len == cap) {
            cap = cap ? cap * 2 : 65536;
            buf = cu_xrealloc(buf, cap);
        }
        n = fread(buf + len, 1, cap - len, fp);
        len += n;
        if (n == 0) {
            if (ferror(fp)) { free(buf); return -1; }
            break;
        }
    }
    *out = buf;
    *outlen = len;
    return 0;
}

static void encode_fixed(const unsigned char *in, size_t len,
                         const char *alpha, int bits, int group, int pad,
                         struct writer *w)
{
    uint64_t acc = 0;
    int nbits = 0, group_count = 0;
    size_t i;
    uint64_t mask = (1ULL << bits) - 1ULL;
    for (i = 0; i < len; i++) {
        acc = (acc << 8) | in[i];
        nbits += 8;
        while (nbits >= bits) {
            int v;
            nbits -= bits;
            v = (int)((acc >> nbits) & mask);
            wch(w, (unsigned char)alpha[v]);
            group_count++;
            if (group_count == group) group_count = 0;
        }
    }
    if (pad && nbits > 0) {
        int v = (int)((acc << (bits - nbits)) & mask);
        wch(w, (unsigned char)alpha[v]);
        nbits = 0;
        group_count++;
        if (group_count == group) group_count = 0;
        while (group_count != 0) {
            wch(w, '=');
            group_count++;
            if (group_count == group) group_count = 0;
        }
    }
}

static void encode_b58(const unsigned char *in, size_t len, struct writer *w)
{
    size_t zeros = 0, n, i;
    unsigned char *num;
    unsigned char *digits = NULL;
    size_t ndig = 0, cap = 0;
    while (zeros < len && in[zeros] == 0) zeros++;
    n = len - zeros;
    num = cu_xmalloc(n ? n : 1);
    for (i = 0; i < n; i++) num[i] = in[len - 1 - i];
    while (n > 0) {
        unsigned long rem = 0;
        for (i = n; i > 0; i--) {
            unsigned long cur = rem * 256UL + num[i - 1];
            num[i - 1] = (unsigned char)(cur / 58UL);
            rem = cur % 58UL;
        }
        if (ndig == cap) {
            cap = cap ? cap * 2 : 64;
            digits = cu_xrealloc(digits, cap);
        }
        digits[ndig++] = (unsigned char)b58_alpha[rem];
        while (n > 0 && num[n - 1] == 0) n--;
    }
    for (i = 0; i < zeros; i++) wch(w, '1');
    for (i = ndig; i > 0; i--) wch(w, digits[i - 1]);
    free(num);
    free(digits);
}

static int encode_z85(const unsigned char *in, size_t len, struct writer *w)
{
    size_t i;
    if (len % 4 != 0) {
        cu_error(0, 0, "invalid input (length must be multiple of 4 characters)");
        return -1;
    }
    for (i = 0; i < len; i += 4) {
        uint32_t v = ((uint32_t)in[i] << 24) | ((uint32_t)in[i + 1] << 16) |
                     ((uint32_t)in[i + 2] << 8) | (uint32_t)in[i + 3];
        unsigned char out[5];
        int j;
        for (j = 4; j >= 0; j--) {
            out[j] = (unsigned char)z85_alpha[v % 85u];
            v /= 85u;
        }
        for (j = 0; j < 5; j++) wch(w, out[j]);
    }
    return 0;
}

static int valid_rem(int codec, int gdata, int group)
{
    if (codec == C_B64 || codec == C_B64URL)
        return gdata == 2 || gdata == 3;
    if (codec == C_B32 || codec == C_B32HEX) {
        (void)group;
        return gdata == 2 || gdata == 4 || gdata == 5 || gdata == 7;
    }
    return 0;
}

static int decode_fixed(const unsigned char *in, size_t len, int codec,
                        const char *alpha, int bits, int group, int pad,
                        int ignore, int *err)
{
    int inv[256];
    int vals[16];
    int i, pos = 0, gdata = 0, gpad = 0, in_pad = 0;
    size_t k;
    for (i = 0; i < 256; i++) inv[i] = -1;
    for (i = 0; i < (1 << bits); i++) inv[(unsigned char)alpha[i]] = i;

    for (k = 0; k < len; k++) {
        unsigned char c = in[k];
        int v;
        if (c == '\n') continue;
        if (pad && c == '=') {
            if (gdata == 0) goto bad;
            in_pad = 1;
            gpad++;
            pos++;
            if (pos == group) {
                int total, nbytes, rem, j;
                uint64_t acc = 0;
                if (!valid_rem(codec, gdata, group) || gpad != group - gdata)
                    goto bad;
                total = gdata * bits;
                nbytes = total / 8;
                rem = total % 8;
                for (j = 0; j < gdata; j++)
                    acc = (acc << bits) | (uint64_t)vals[j];
                if (rem > 0 && (acc & ((1ULL << rem) - 1ULL)) != 0)
                    goto bad;
                for (j = 0; j < nbytes; j++) {
                    int shift = total - 8 * (j + 1);
                    put_byte((int)((acc >> shift) & 0xffu), err);
                }
                pos = gdata = gpad = in_pad = 0;
            }
            continue;
        }
        v = inv[c];
        if (v < 0) {
            if (ignore) continue;
            goto bad;
        }
        if (in_pad) goto bad;
        vals[pos++] = v;
        gdata++;
        if (pos == group) {
            uint64_t acc = 0;
            int j, nbytes = gdata * bits / 8;
            for (j = 0; j < gdata; j++) acc = (acc << bits) | (uint64_t)vals[j];
            for (j = 0; j < nbytes; j++) {
                int shift = gdata * bits - 8 * (j + 1);
                put_byte((int)((acc >> shift) & 0xffu), err);
            }
            pos = gdata = gpad = in_pad = 0;
        }
    }
    if (pos > 0) {
        int total, nbytes, rem, j;
        uint64_t acc = 0;
        if (in_pad || gpad > 0) goto bad;
        if (!valid_rem(codec, gdata, group)) goto bad;
        total = gdata * bits;
        nbytes = total / 8;
        rem = total % 8;
        for (j = 0; j < gdata; j++) acc = (acc << bits) | (uint64_t)vals[j];
        if (rem > 0 && (acc & ((1ULL << rem) - 1ULL)) != 0) goto bad;
        for (j = 0; j < nbytes; j++) {
            int shift = total - 8 * (j + 1);
            put_byte((int)((acc >> shift) & 0xffu), err);
        }
    }
    return 0;
bad:
    cu_error(0, 0, "invalid input");
    return -1;
}

static int decode_b16(const unsigned char *in, size_t len, int ignore, int *err)
{
    int have = 0, cur = 0;
    size_t k;
    for (k = 0; k < len; k++) {
        unsigned char c = in[k];
        int v = -1;
        if (c == '\n') continue;
        if (c >= '0' && c <= '9') v = c - '0';
        else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
        if (v < 0) {
            if (ignore) continue;
            cu_error(0, 0, "invalid input");
            return -1;
        }
        if (!have) { cur = v; have = 1; }
        else { put_byte((cur << 4) | v, err); have = 0; }
    }
    if (have) { cu_error(0, 0, "invalid input"); return -1; }
    return 0;
}

static int decode_b2(const unsigned char *in, size_t len, int lsb, int ignore, int *err)
{
    int count = 0, cur = 0;
    size_t k;
    for (k = 0; k < len; k++) {
        unsigned char c = in[k];
        int bit;
        if (c == '\n') continue;
        if (c != '0' && c != '1') {
            if (ignore) continue;
            cu_error(0, 0, "invalid input");
            return -1;
        }
        bit = c - '0';
        if (lsb) cur |= bit << count;
        else cur = (cur << 1) | bit;
        count++;
        if (count == 8) { put_byte(cur, err); count = 0; cur = 0; }
    }
    if (count != 0) { cu_error(0, 0, "invalid input"); return -1; }
    return 0;
}

static int decode_b58(const unsigned char *in, size_t len, int ignore, int *err)
{
    int inv[256];
    unsigned char *num = NULL;
    size_t n = 0, cap = 0, zeros = 0, k;
    int i, started = 0;
    for (i = 0; i < 256; i++) inv[i] = -1;
    for (i = 0; b58_alpha[i]; i++) inv[(unsigned char)b58_alpha[i]] = i;
    for (k = 0; k < len; k++) {
        unsigned char c = in[k];
        int d;
        if (c == '\n') continue;
        d = inv[c];
        if (d < 0) {
            if (ignore) continue;
            free(num);
            cu_error(0, 0, "invalid input");
            return -1;
        }
        if (!started && d == 0) { zeros++; continue; }
        started = 1;
        {
            unsigned long carry = (unsigned long)d;
            size_t j;
            for (j = 0; j < n; j++) {
                unsigned long cur = (unsigned long)num[j] * 58UL + carry;
                num[j] = (unsigned char)(cur & 0xffu);
                carry = cur >> 8;
            }
            while (carry) {
                if (n == cap) {
                    cap = cap ? cap * 2 : 64;
                    num = cu_xrealloc(num, cap);
                }
                num[n++] = (unsigned char)(carry & 0xffu);
                carry >>= 8;
            }
        }
    }
    for (k = 0; k < zeros; k++) put_byte(0, err);
    for (k = n; k > 0; k--) put_byte(num[k - 1], err);
    free(num);
    return 0;
}

static int decode_z85(const unsigned char *in, size_t len, int ignore, int *err)
{
    int inv[256];
    int i, count = 0;
    uint64_t acc = 0;
    size_t k;
    for (i = 0; i < 256; i++) inv[i] = -1;
    for (i = 0; z85_alpha[i]; i++) inv[(unsigned char)z85_alpha[i]] = i;
    for (k = 0; k < len; k++) {
        unsigned char c = in[k];
        int d;
        if (c == '\n') continue;
        d = inv[c];
        if (d < 0) {
            if (ignore) continue;
            cu_error(0, 0, "invalid input");
            return -1;
        }
        acc = acc * 85u + (uint64_t)d;
        count++;
        if (count == 5) {
            if (acc > 0xffffffffULL) {
                cu_error(0, 0, "invalid input");
                return -1;
            }
            put_byte((int)((acc >> 24) & 0xffu), err);
            put_byte((int)((acc >> 16) & 0xffu), err);
            put_byte((int)((acc >> 8) & 0xffu), err);
            put_byte((int)(acc & 0xffu), err);
            count = 0;
            acc = 0;
        }
    }
    if (count != 0) { cu_error(0, 0, "invalid input"); return -1; }
    return 0;
}

int main(int argc, char **argv)
{
    int codec = C_NONE, decode = 0, ignore = 0, endopts = 0;
    long width = 76;
    const char *file = NULL;
    int i, status = 0;
    FILE *fp = stdin;
    unsigned char *in = NULL;
    size_t len = 0;
    int err = 0;
    struct writer w = { 76, 0, 0 };

    cu_init(argv[0]);
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!endopts && strcmp(a, "--") == 0) { endopts = 1; continue; }
        if (!endopts && a[0] == '-' && a[1] == '-' && a[2] != '\0') {
            const char *name = a + 2;
            const char *eq = strchr(name, '=');
            size_t nl = eq ? (size_t)(eq - name) : strlen(name);
            static const char *names[] = {
                "base64", "base64url", "base58", "base32", "base32hex",
                "base16", "base2msbf", "base2lsbf", "decode",
                "ignore-garbage", "wrap", "z85", "help", "version"
            };
            int match = -1, count = 0;
            size_t j;
            for (j = 0; j < sizeof names / sizeof names[0]; j++) {
                if (strlen(names[j]) == nl && strncmp(names[j], name, nl) == 0) {
                    match = (int)j; count = 1; break;
                }
                if (strlen(names[j]) > nl && strncmp(names[j], name, nl) == 0) {
                    match = (int)j;
                    count++;
                }
            }
            if (count == 0) {
                cu_error(0, 0, "unrecognized option '--%.*s'", (int)nl, name);
                return 1;
            }
            if (count > 1) {
                cu_error(0, 0, "option '--%.*s' is ambiguous", (int)nl, name);
                return 1;
            }
            switch (match) {
            case 0: codec = C_B64; break;
            case 1: codec = C_B64URL; break;
            case 2: codec = C_B58; break;
            case 3: codec = C_B32; break;
            case 4: codec = C_B32HEX; break;
            case 5: codec = C_B16; break;
            case 6: codec = C_B2MSB; break;
            case 7: codec = C_B2LSB; break;
            case 8: decode = 1; break;
            case 9: ignore = 1; break;
            case 10: {
                const char *val;
                if (eq) val = eq + 1;
                else if (i + 1 < argc) val = argv[++i];
                else { cu_error(0, 0, "option '--wrap' requires an argument"); return 1; }
                if (!*val) { cu_error(0, 0, "invalid wrap size: '%s'", val); return 1; }
                {
                    char *end = NULL;
                    width = strtol(val, &end, 10);
                    if (!end || *end != '\0' || width < 0) {
                        cu_error(0, 0, "invalid wrap size: '%s'", val);
                        return 1;
                    }
                }
                break;
            }
            case 11: codec = C_Z85; break;
            case 12:
                printf("Usage: basenc [OPTION]... [FILE]\n");
                return 0;
            case 13:
                printf("%s (ufo-coreutils) 1.0\nProfile: %s\n", cu_prog, cu_profile_name());
                return 0;
            }
            continue;
        }
        if (!endopts && a[0] == '-' && a[1] != '\0') {
            const char *p = a + 1;
            while (*p) {
                if (*p == 'd') { decode = 1; p++; }
                else if (*p == 'i') { ignore = 1; p++; }
                else if (*p == 'w') {
                    const char *val;
                    if (p[1]) { val = p + 1; p += strlen(p); }
                    else if (i + 1 < argc) { val = argv[++i]; p++; }
                    else { cu_error(0, 0, "option requires an argument -- 'w'"); return 1; }
                    {
                        char *end = NULL;
                        width = strtol(val, &end, 10);
                        if (!end || *end != '\0' || width < 0) {
                            cu_error(0, 0, "invalid wrap size: '%s'", val);
                            return 1;
                        }
                    }
                } else {
                    cu_error(0, 0, "invalid option -- '%c'", *p);
                    return 1;
                }
            }
            continue;
        }
        if (file) {
            cu_error(0, 0, "extra operand '%s'", a);
            return 1;
        }
        file = a;
    }
    if (codec == C_NONE) {
        cu_error(0, 0, "please specify an encoding");
        return 1;
    }
    if (file && strcmp(file, "-") != 0) {
        fp = fopen(file, "rb");
        if (!fp) {
            cu_error(1, errno, "%s", file);
            return 1;
        }
    }
    if (read_all(fp, &in, &len) != 0) {
        cu_error(1, errno, "read error");
        if (fp != stdin) fclose(fp);
        return 1;
    }
    if (fp != stdin) fclose(fp);
    w.width = width;
    if (!decode) {
        switch (codec) {
        case C_B64: encode_fixed(in, len, b64_alpha, 6, 4, 1, &w); break;
        case C_B64URL: encode_fixed(in, len, b64url_alpha, 6, 4, 1, &w); break;
        case C_B32: encode_fixed(in, len, b32_alpha, 5, 8, 1, &w); break;
        case C_B32HEX: encode_fixed(in, len, b32hex_alpha, 5, 8, 1, &w); break;
        case C_B16: encode_fixed(in, len, b16_alpha, 4, 2, 0, &w); break;
        case C_B2MSB: encode_fixed(in, len, "01", 1, 8, 0, &w); break;
        case C_B2LSB: {
            size_t k;
            for (k = 0; k < len; k++) {
                int b;
                for (b = 0; b < 8; b++) wch(&w, ((in[k] >> b) & 1) ? '1' : '0');
            }
            break;
        }
        case C_B58: encode_b58(in, len, &w); break;
        case C_Z85:
            if (encode_z85(in, len, &w) != 0) status = 1;
            break;
        default: break;
        }
        wfinish(&w);
        if (w.err || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    } else {
        int rc = 0;
        switch (codec) {
        case C_B64: rc = decode_fixed(in, len, codec, b64_alpha, 6, 4, 1, ignore, &err); break;
        case C_B64URL: rc = decode_fixed(in, len, codec, b64url_alpha, 6, 4, 1, ignore, &err); break;
        case C_B32: rc = decode_fixed(in, len, codec, b32_alpha, 5, 8, 1, ignore, &err); break;
        case C_B32HEX: rc = decode_fixed(in, len, codec, b32hex_alpha, 5, 8, 1, ignore, &err); break;
        case C_B16: rc = decode_b16(in, len, ignore, &err); break;
        case C_B2MSB: rc = decode_b2(in, len, 0, ignore, &err); break;
        case C_B2LSB: rc = decode_b2(in, len, 1, ignore, &err); break;
        case C_B58: rc = decode_b58(in, len, ignore, &err); break;
        case C_Z85: rc = decode_z85(in, len, ignore, &err); break;
        default: break;
        }
        if (rc != 0 || err) status = 1;
        if (err || fflush(stdout) != 0 || ferror(stdout)) {
            cu_error(0, errno, "write error");
            status = 1;
        }
    }
    free(in);
    return status;
}
