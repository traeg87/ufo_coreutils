#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <wchar.h>
#include <unistd.h>

struct counts {
    unsigned long long lines, words, chars, bytes, maxline;
};

struct result {
    char *name;
    struct counts c;
};

static int count_fd(int fd, int want_chars, int bytes_only, struct counts *out)
{
    char buf[65536];
    int in_word = 0;
    unsigned long long lines = 0, words = 0, chars = 0, bytes = 0;
    unsigned long long maxline = 0, col = 0;
    mbstate_t st;
    char *carry;
    size_t carry_cap = MB_CUR_MAX > 16 ? MB_CUR_MAX : 16;
    size_t carry_len = 0;

    carry = cu_xmalloc(carry_cap);
    memset(&st, 0, sizeof st);
    memset(out, 0, sizeof *out);
    if (bytes_only) {
        struct stat st;
        off_t cur = lseek(fd, 0, SEEK_CUR);
        if (cur >= 0 && fstat(fd, &st) == 0 && S_ISREG(st.st_mode) &&
            st.st_size > 0 && cur <= st.st_size) {
            out->bytes = (unsigned long long)(st.st_size - cur);
            free(carry);
            return 0;
        }
    }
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
            if (c == '\n') {
                lines++;
                if (col > maxline) maxline = col;
                col = 0;
            } else if (c == '\t') {
                col = (col / 8 + 1) * 8;
            } else if (c == '\b') {
                if (col > 0) col--;
            } else if (c != '\r') {
                col++;
            }
            if (c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r') {
                in_word = 0;
            } else if (!in_word) {
                in_word = 1;
                words++;
            }
        }
        if (want_chars) {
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
                    if (r == (size_t)-1) {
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
    if (col > maxline) maxline = col;
    if (want_chars && carry_len > 0) chars += carry_len;
    out->lines = lines;
    out->words = words;
    out->bytes = bytes;
    out->chars = want_chars ? chars : 0;
    out->maxline = maxline;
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

static int add_name(char ***v, size_t *n, size_t *cap, const char *s)
{
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *v = cu_xrealloc(*v, *cap * sizeof **v);
    }
    (*v)[(*n)++] = cu_xstrdup(s);
    return 0;
}

int main(int argc, char **argv)
{
    int opt;
    int wl = 0, ww = 0, wc = 0, wm = 0, wL = 0;
    int status = 0, i;
    size_t nfiles = 0, names_cap = 0;
    char **names = NULL;
    struct result *res;
    struct counts total;
    unsigned long long width = 1;
    const char *files0 = NULL;
    int total_mode = 0; /* 0 auto, 1 always, 2 only, 3 never */
    int show_name, show_total;

    cu_init(argv[0]);
    setlocale(LC_CTYPE, "");
    while ((opt = getopt(argc, argv, "cmlwLF:T:")) != -1) {
        switch (opt) {
        case 'c': wc = 1; break;
        case 'm': wm = 1; break;
        case 'l': wl = 1; break;
        case 'w': ww = 1; break;
        case 'L': wL = 1; break;
        case 'F': files0 = optarg; break;
        case 'T':
            if (strcmp(optarg, "auto") == 0) total_mode = 0;
            else if (strcmp(optarg, "always") == 0) total_mode = 1;
            else if (strcmp(optarg, "only") == 0) total_mode = 2;
            else if (strcmp(optarg, "never") == 0) total_mode = 3;
            else { cu_error(2, 0, "invalid argument '%s' for '--total'", optarg); return 2; }
            break;
        default: return 2;
        }
    }
    if (files0 && argc - optind > 0) {
        cu_error(2, 0, "extra operand '%s'", argv[optind]);
        return 2;
    }
    if (files0) {
        FILE *fp = strcmp(files0, "-") == 0 ? stdin : fopen(files0, "r");
        char *data = NULL;
        size_t cap = 0, len = 0, pos;
        if (!fp) { cu_error(0, errno, "%s", files0); return 1; }
        for (;;) {
            size_t got;
            if (cap < len + 4096) { cap = cap ? cap * 2 : 8192; data = cu_xrealloc(data, cap); }
            got = fread(data + len, 1, cap - len, fp);
            len += got;
            if (got == 0) break;
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", files0); if (fp != stdin) fclose(fp); free(data); return 1; }
        if (fp != stdin) fclose(fp);
        pos = 0;
        while (pos < len) {
            size_t end = pos;
            while (end < len && data[end] != '\0') end++;
            if (end > pos) {
                char *nm = cu_xstrndup(data + pos, end - pos);
                add_name(&names, &nfiles, &names_cap, nm);
                free(nm);
            }
            pos = end + 1;
        }
        free(data);
    } else {
        for (i = optind; i < argc; i++) add_name(&names, &nfiles, &names_cap, argv[i]);
    }
    if (!(wl || ww || wc || wm || wL)) wl = ww = wc = 1;
    res = cu_xcalloc(nfiles > 0 ? nfiles : 1, sizeof *res);
    memset(&total, 0, sizeof total);

    for (i = 0; i < (int)(nfiles > 0 ? nfiles : 1); i++) {
        const char *name = nfiles > 0 ? names[i] : NULL;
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
        if (count_fd(fd, wm, wc && !wl && !ww && !wm && !wL, &c) != 0) {
            cu_error(0, errno, "%s", name ? name : "standard input");
            status = 1;
        } else {
            res[i].name = name ? cu_xstrdup(name) : NULL;
            res[i].c = c;
            total.lines += c.lines;
            total.words += c.words;
            total.chars += c.chars;
            total.bytes += c.bytes;
            if (c.maxline > total.maxline) total.maxline = c.maxline;
        }
        if (fd != STDIN_FILENO && close(fd) != 0) {
            cu_error(0, errno, "%s", name);
            status = 1;
        }
    }

    for (i = 0; i < (int)(nfiles > 0 ? nfiles : 1); i++) {
        if (nfiles > 0 && !res[i].name) continue;
        if (wl && num_width(res[i].c.lines) > width) width = num_width(res[i].c.lines);
        if (ww && num_width(res[i].c.words) > width) width = num_width(res[i].c.words);
        if (wm && num_width(res[i].c.chars) > width) width = num_width(res[i].c.chars);
        if (wc && num_width(res[i].c.bytes) > width) width = num_width(res[i].c.bytes);
        if (wL && num_width(res[i].c.maxline) > width) width = num_width(res[i].c.maxline);
    }
    show_name = (nfiles > 0);
    show_total = total_mode == 1 || (total_mode == 0 && nfiles > 1) || total_mode == 2;
    if (total_mode == 2) width = 1;
    for (i = 0; i < (int)(nfiles > 0 ? nfiles : 1); i++) {
        const char *name = res[i].name;
        if (total_mode == 2) break;
        if (nfiles > 0 && !name) continue;
        if (nfiles == 0 && i > 0) continue;
        {
            int first = 1;
            struct counts *c = &res[i].c;
            if (wl) { printf("%*llu", (int)width, c->lines); first = 0; }
            if (ww) { printf("%s%*llu", first ? "" : " ", (int)width, c->words); first = 0; }
            if (wm) { printf("%s%*llu", first ? "" : " ", (int)width, c->chars); first = 0; }
            if (wc) { printf("%s%*llu", first ? "" : " ", (int)width, c->bytes); first = 0; }
            if (wL) { printf("%s%*llu", first ? "" : " ", (int)width, c->maxline); first = 0; }
            if (show_name) printf(" %s", name ? name : "standard input");
            putchar('\n');
        }
    }
    if (show_total) {
        int first = 1;
        if (wl) { printf("%*llu", (int)width, total.lines); first = 0; }
        if (ww) { printf("%s%*llu", first ? "" : " ", (int)width, total.words); first = 0; }
        if (wm) { printf("%s%*llu", first ? "" : " ", (int)width, total.chars); first = 0; }
        if (wc) { printf("%s%*llu", first ? "" : " ", (int)width, total.bytes); first = 0; }
        if (wL) { printf("%s%*llu", first ? "" : " ", (int)width, total.maxline); first = 0; }
        if (total_mode != 2) printf(" total");
        putchar('\n');
    }
    for (i = 0; i < (int)nfiles; i++) { free(res[i].name); free(names[i]); }
    free(res);
    free(names);
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
