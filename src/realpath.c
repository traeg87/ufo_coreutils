#include "cu.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void append_comp(char **res, size_t *len, size_t *cap, const char *comp, size_t clen)
{
    size_t need = *len + (clen ? clen + 1 : 0) + 1;
    if (need > *cap) {
        while (*cap < need) *cap *= 2;
        *res = cu_xrealloc(*res, *cap);
    }
    if (clen == 0) return;
    if (*len == 0) {
        memcpy(*res, comp, clen);
        *len = clen;
    } else if (*len == 1 && (*res)[0] == '/') {
        memcpy(*res + 1, comp, clen);
        *len = 1 + clen;
    } else {
        (*res)[(*len)++] = '/';
        memcpy(*res + *len, comp, clen);
        *len += clen;
    }
    (*res)[*len] = '\0';
}

static char *get_cwd(void)
{
    size_t cap = 256;
    for (;;) {
        char *b = cu_xmalloc(cap);
        if (getcwd(b, cap)) return b;
        free(b);
        if (errno != ERANGE) return NULL;
        if (cap > SIZE_MAX / 2) { errno = ENOMEM; return NULL; }
        cap *= 2;
    }
}

/* Expand a path when the last component may not exist (-E). */
static char *expand_missing(const char *path, int depth)
{
    int absolute;
    char *res;
    size_t len = 0, cap = 64;
    const char *p;
    size_t plen;
    int trailing_slash;

    if (depth > 40) { errno = ELOOP; return NULL; }
    if (!path || !*path) { errno = ENOENT; return NULL; }
    plen = strlen(path);
    trailing_slash = (plen > 0 && path[plen - 1] == '/');
    absolute = (path[0] == '/');
    if (absolute) {
        res = cu_xmalloc(2);
        res[0] = '/';
        res[1] = '\0';
        len = 1;
        cap = 2;
    } else {
        res = get_cwd();
        if (!res) return NULL;
        len = strlen(res);
        cap = len + 1;
    }

    p = path;
    while (*p) {
        const char *start;
        size_t clen;
        char *comp, *cand, *canon;
        int last;

        while (*p == '/') p++;
        if (!*p) break;
        start = p;
        while (*p && *p != '/') p++;
        clen = (size_t)(p - start);
        {
            const char *q = p;
            while (*q == '/') q++;
            last = (*q == '\0');
        }
        comp = cu_xstrndup(start, clen);
        if (strcmp(comp, ".") == 0) {
            free(comp);
            continue;
        }
        if (strcmp(comp, "..") == 0) {
            if (!(len == 1 && res[0] == '/')) {
                while (len > 0 && res[len - 1] != '/') len--;
                if (len > 0) {
                    if (len == 1 && res[0] == '/') { /* keep root */ }
                    else len--;
                }
                if (len == 0 && absolute) { res[0] = '/'; len = 1; }
            }
            res[len] = '\0';
            free(comp);
            continue;
        }
        cand = cu_xmalloc(len + clen + 2);
        if (len == 1 && res[0] == '/') {
            memcpy(cand, "/", 1);
            memcpy(cand + 1, comp, clen);
            cand[1 + clen] = '\0';
        } else {
            memcpy(cand, res, len);
            cand[len] = '/';
            memcpy(cand + len + 1, comp, clen);
            cand[len + 1 + clen] = '\0';
        }
        canon = realpath(cand, NULL);
        if (canon) {
            free(res);
            res = cu_xstrdup(canon);
            len = strlen(res);
            cap = len + 1;
            free(canon);
            free(cand);
            free(comp);
            continue;
        }
        if (errno == ENOENT) {
            if (!last) {
                free(cand);
                free(comp);
                free(res);
                errno = ENOENT;
                return NULL;
            }
            /* The last component is missing. If it is a dangling symbolic
             * link, expand the target; otherwise append it lexically. */
            {
                char *tgt = NULL;
                size_t tcap = 256;
                int rerr = 0;
                for (;;) {
                    ssize_t n;
                    tgt = cu_xmalloc(tcap);
                    n = readlink(cand, tgt, tcap);
                    if (n < 0) { rerr = errno; free(tgt); tgt = NULL; break; }
                    if ((size_t)n < tcap) { tgt[n] = '\0'; break; }
                    free(tgt);
                    tgt = NULL;
                    if (tcap > SIZE_MAX / 2) { rerr = ENAMETOOLONG; break; }
                    tcap *= 2;
                }
                if (tgt) {
                    char *next, *out;
                    size_t tl = strlen(tgt);
                    if (tgt[0] == '/') {
                        next = cu_xstrdup(tgt);
                    } else {
                        next = cu_xmalloc(len + tl + 2);
                        memcpy(next, res, len);
                        next[len] = '/';
                        memcpy(next + len + 1, tgt, tl + 1);
                    }
                    free(tgt);
                    free(cand);
                    free(comp);
                    free(res);
                    if (depth >= 40) { free(next); errno = ELOOP; return NULL; }
                    out = expand_missing(next, depth + 1);
                    free(next);
                    return out;
                }
                if (rerr != EINVAL && rerr != ENOENT) {
                    free(cand);
                    free(comp);
                    free(res);
                    errno = rerr;
                    return NULL;
                }
            }
            append_comp(&res, &len, &cap, comp, clen);
            free(cand);
            free(comp);
            break;
        } else {
            int e = errno;
            free(cand);
            free(comp);
            free(res);
            errno = e;
            return NULL;
        }
    }

    if (trailing_slash) {
        struct stat st;
        if (stat(res, &st) == 0 && !S_ISDIR(st.st_mode)) {
            free(res);
            errno = ENOTDIR;
            return NULL;
        }
    }
    return res;
}

int main(int argc, char **argv)
{
    int opt, mode = 0; /* 0 default, 1 = -E, 2 = -e */
    char *res = NULL;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "Ee")) != -1) {
        switch (opt) {
        case 'E': mode = 1; break;
        case 'e': mode = 2; break;
        default: return 2;
        }
    }
    if (optind + 1 != argc) {
        cu_error(2, 0, "usage: realpath [-E|-e] file");
        return 2;
    }
    if (mode == 1) {
        res = expand_missing(argv[optind], 0);
    } else {
        res = realpath(argv[optind], NULL);
    }
    if (!res || !*res) {
        int e = errno ? errno : ENOENT;
        free(res);
        cu_error(0, e, "%s", argv[optind]);
        return 1;
    }
    if (puts(res) == EOF || (fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        free(res);
        return 1;
    }
    free(res);
    return 0;
}
