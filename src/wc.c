#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <unistd.h>

struct counts {
    unsigned long long lines, words, chars, bytes;
};

struct result {
    char *name;
    struct counts c;
};

static int count_fd(int fd, int want_chars, struct counts *out)
{
    char buf[65536];
    int in_word = 0;
    unsigned long long lines = 0, words = 0, chars = 0, bytes = 0;
    mbstate_t st;
    char *carry;
    size_t carry_cap = MB_CUR_MAX > 16 ? MB_CUR_MAX : 16;
    size_t carry_len = 0;

    carry = cu_xmalloc(carry_cap);
    memset(&st, 0, sizeof st);
    memset(out, 0, sizeof *out);
    for (;;) {
        ssize_t n = read(fd, buf, sizeof buf);
        ssize_t i;
        if (n < 0) {
            int e = errno;
            if (errno == EINTR) continue;
            free(carry);
            errno = e;
            return -1;
        }
        if (n == 0) break;
        bytes += (unsigned long long)n;
        for (i = 0; i < n; i++) {
            unsigned char c = (unsigned char)buf[i];
            if (c == '\n') lines++;
            if (c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r') {
                in_word = 0;
            } else if (!in_word) {
                in_word = 1;
                words++;
            }
        }
        if (want_chars) {
            /* Decode multibyte characters, keeping an incomplete tail. */
            char *p = buf;
            ssize_t left = n;
            if (carry_len > 0) {
                size_t need = carry_cap - carry_len;
                size_t take = (size_t)left < need ? (size_t)left : need;
                memcpy(carry + carry_len, p, take);
                carry_len += take;
                p += take;
                left -= (ssize_t)take;
                for (;;) {
                    wchar_t wc;
                    size_t r = mbrtowc(&wc, carry, carry_len, &st);
                    if (r == (size_t)-2) break;
                    if (r == (size_t)-1 || r == (size_t)-2) {
                        chars++;
                        memmove(carry, carry + 1, --carry_len);
                        memset(&st, 0, sizeof st);
                        continue;
                    }
                    if (r == 0) r = 1;
                    chars++;
                    carry_len -= r;
                    if (carry_len) memmove(carry, carry + r, carry_len);
                    if (carry_len == 0) break;
                }
            }
            while (left > 0) {
                wchar_t wc;
                size_t r = mbrtowc(&wc, p, (size_t)left, &st);
                if (r == (size_t)-2) {
                    if ((size_t)left < carry_cap) {
                        memcpy(carry, p, (size_t)left);
                        carry_len = (size_t)left;
                        break;
                    }
                    chars++;
                    memset(&st, 0, sizeof st);
                    p++;
                    left--;
                } else if (r == (size_t)-1) {
                    chars++;
                    memset(&st, 0, sizeof st);
                    p++;
                    left--;
                } else {
                    if (r == 0) r = 1;
                    chars++;
                    p += r;
                    left -= (ssize_t)r;
                }
            }
        }
    }
    if (want_chars && carry_len > 0) {
        /* Incomplete trailing sequence counts as bytes. */
        chars += carry_len;
    }
    out->lines = lines;
    out->words = words;
    out->bytes = bytes;
    out->chars = want_chars ? chars : 0;
    free(carry);
    return 0;
}

static unsigned long long num_width(unsigned long long v)
{
    unsigned long long d = 1;
    while (v >= 10) {
        v /= 10;
        d++;
    }
    return d;
}

int main(int argc, char **argv)
{
    int opt;
    int wl = 0, ww = 0, wc = 0, wm = 0;
    int status = 0, i, nfiles;
    struct result *res;
    struct counts total;
    int have_total = 0;
    unsigned long long width = 1;
    int show_name;

    cu_init(argv[0]);
    setlocale(LC_CTYPE, "");
    while ((opt = getopt(argc, argv, "cmlw")) != -1) {
        switch (opt) {
        case 'c': wc = 1; break;
        case 'm': wm = 1; break;
        case 'l': wl = 1; break;
        case 'w': ww = 1; break;
        default: return 2;
        }
    }
    if (!(wl || ww || wc || wm)) wl = ww = wc = 1;
    nfiles = argc - optind;
    res = cu_xcalloc((size_t)(nfiles > 0 ? nfiles : 1), sizeof *res);
    memset(&total, 0, sizeof total);

    for (i = 0; i < (nfiles > 0 ? nfiles : 1); i++) {
        const char *name = nfiles > 0 ? argv[optind + i] : NULL;
        int fd;
        struct counts c;
        if (!name || strcmp(name, "-") == 0) {
            fd = STDIN_FILENO;
        } else {
            fd = open(name, O_RDONLY);
            if (fd < 0) {
                cu_error(0, errno, "%s", name);
                status = 1;
                continue;
            }
        }
        if (count_fd(fd, wm, &c) != 0) {
            cu_error(0, errno, "%s", name ? name : "standard input");
            status = 1;
        } else {
            res[i].name = name ? cu_xstrdup(name) : NULL;
            res[i].c = c;
            total.lines += c.lines;
            total.words += c.words;
            total.chars += c.chars;
            total.bytes += c.bytes;
            have_total = 1;
        }
        if (fd != STDIN_FILENO && close(fd) != 0) {
            cu_error(0, errno, "%s", name);
            status = 1;
        }
    }
    (void)have_total;

    for (i = 0; i < (nfiles > 0 ? nfiles : 1); i++) {
        if (nfiles > 0 && !res[i].name) continue;
        if (wl && num_width(res[i].c.lines) > width) width = num_width(res[i].c.lines);
        if (ww && num_width(res[i].c.words) > width) width = num_width(res[i].c.words);
        if (wm && num_width(res[i].c.chars) > width) width = num_width(res[i].c.chars);
        if (wc && num_width(res[i].c.bytes) > width) width = num_width(res[i].c.bytes);
    }
    show_name = (nfiles > 0);
    for (i = 0; i < (nfiles > 0 ? nfiles : 1); i++) {
        const char *name = res[i].name;
        if (nfiles > 0 && !name) continue;
        if (nfiles == 0 && i > 0) continue;
        {
            int first = 1;
            struct counts *c = &res[i].c;
            if (wl) { printf("%*llu", (int)width, c->lines); first = 0; }
            if (ww) { printf("%s%*llu", first ? "" : " ", (int)width, c->words); first = 0; }
            if (wm) { printf("%s%*llu", first ? "" : " ", (int)width, c->chars); first = 0; }
            if (wc) { printf("%s%*llu", first ? "" : " ", (int)width, c->bytes); first = 0; }
            if (show_name) printf(" %s", name ? name : "standard input");
            putchar('\n');
        }
    }
    if (nfiles > 1) {
        int first = 1;
        if (wl) { printf("%*llu", (int)width, total.lines); first = 0; }
        if (ww) { printf("%s%*llu", first ? "" : " ", (int)width, total.words); first = 0; }
        if (wm) { printf("%s%*llu", first ? "" : " ", (int)width, total.chars); first = 0; }
        if (wc) { printf("%s%*llu", first ? "" : " ", (int)width, total.bytes); first = 0; }
        printf(" total\n");
    }
    for (i = 0; i < (nfiles > 0 ? nfiles : 1); i++) free(res[i].name);
    free(res);
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
