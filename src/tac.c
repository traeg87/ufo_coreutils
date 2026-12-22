#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct sep_match {
    size_t start;
    size_t end;
};

static int emit(const char *buf, size_t start, size_t end, int *status)
{
    size_t len = end - start;
    if (len == 0) return 0;
    if (fwrite(buf + start, 1, len, stdout) != len) {
        cu_error(0, errno, "write error");
        *status = 1;
        return -1;
    }
    return 0;
}

static int find_matches(const char *buf, size_t len, const char *sep,
                        size_t seplen, int regex_mode,
                        struct sep_match **out, size_t *n_out, int *status)
{
    struct sep_match *v = NULL;
    size_t n = 0, cap = 0;
    size_t pos = 0;

    if (!regex_mode) {
        if (seplen == 0) {
            cu_error(0, 0, "separator cannot be empty");
            *status = 1;
            return -1;
        }
        while (pos + seplen <= len) {
            if (memcmp(buf + pos, sep, seplen) == 0) {
                if (n == cap) {
                    cap = cap ? cap * 2 : 16;
                    v = cu_xrealloc(v, cap * sizeof *v);
                }
                v[n].start = pos;
                v[n].end = pos + seplen;
                n++;
                pos += seplen;
            } else {
                pos++;
            }
        }
    } else {
        regex_t re;
        int rc = regcomp(&re, sep, 0);
        if (rc != 0) {
            char msg[256];
            regerror(rc, &re, msg, sizeof msg);
            cu_error(0, 0, "invalid regular expression: %s", msg);
            *status = 1;
            return -1;
        }
        while (pos <= len) {
            regmatch_t m;
            int e = regexec(&re, buf + pos, 1, &m, pos ? REG_NOTBOL : 0);
            size_t ms, me;
            if (e != 0) break;
            if (m.rm_so < 0 || m.rm_eo < m.rm_so) break;
            ms = pos + (size_t)m.rm_so;
            me = pos + (size_t)m.rm_eo;
            if (me == ms) {
                pos++;
                continue;
            }
            if (n == cap) {
                cap = cap ? cap * 2 : 16;
                v = cu_xrealloc(v, cap * sizeof *v);
            }
            v[n].start = ms;
            v[n].end = me;
            n++;
            pos = me;
        }
        regfree(&re);
    }
    *out = v;
    *n_out = n;
    return 0;
}

static int reverse_buffer(const char *buf, size_t len, const char *sep,
                          size_t seplen, int before, int regex_mode, int *status)
{
    struct sep_match *m = NULL;
    size_t n = 0, i;
    int rc = find_matches(buf, len, sep, seplen, regex_mode, &m, &n, status);
    if (rc != 0) return rc;
    if (n == 0) {
        if (emit(buf, 0, len, status) != 0) { free(m); return -1; }
        free(m);
        return 0;
    }
    if (!before) {
        if (m[n - 1].end < len) {
            if (emit(buf, m[n - 1].end, len, status) != 0) { free(m); return -1; }
        }
        for (i = n; i-- > 0;) {
            size_t start = (i == 0) ? 0 : m[i - 1].end;
            if (emit(buf, start, m[i].end, status) != 0) { free(m); return -1; }
        }
    } else {
        if (emit(buf, m[n - 1].start, len, status) != 0) { free(m); return -1; }
        for (i = n - 1; i > 0; i--) {
            if (emit(buf, m[i - 1].start, m[i].start, status) != 0) { free(m); return -1; }
        }
        if (m[0].start > 0) {
            if (emit(buf, 0, m[0].start, status) != 0) { free(m); return -1; }
        }
    }
    free(m);
    return 0;
}

static int process_fd(int fd, const char *sep, size_t seplen,
                      int before, int regex_mode, int *status)
{
    size_t len = 0;
    char *buf = cu_slurp_fd(fd, &len);
    int rc;
    if (!buf) {
        cu_error(0, errno, "read error");
        *status = 1;
        return -1;
    }
    rc = reverse_buffer(buf, len, sep, seplen, before, regex_mode, status);
    free(buf);
    return rc;
}

int main(int argc, char **argv)
{
    int opt, before = 0, regex_mode = 0, status = 0, i;
    const char *sep = "\n";
    size_t seplen = 1;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "brs:")) != -1) {
        switch (opt) {
        case 'b': before = 1; break;
        case 'r': regex_mode = 1; break;
        case 's': sep = optarg; seplen = strlen(sep); break;
        default: return 2;
        }
    }
    if (optind == argc) {
        process_fd(STDIN_FILENO, sep, seplen, before, regex_mode, &status);
    } else {
        for (i = optind; i < argc; i++) {
            int fd;
            int is_stdin = (strcmp(argv[i], "-") == 0);
            if (is_stdin) {
                fd = STDIN_FILENO;
            } else {
                fd = open(argv[i], O_RDONLY);
                if (fd < 0) {
                    cu_error(0, errno, "%s", argv[i]);
                    status = 1;
                    continue;
                }
            }
            process_fd(fd, sep, seplen, before, regex_mode, &status);
            if (!is_stdin && close(fd) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
