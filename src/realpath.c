#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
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

/* Expand a path when the last component may not exist (-E). */
static char *expand_path(const char *path)
{
    int absolute = (path[0] == '/');
    char *res = cu_xmalloc(64);
    size_t len = 0, cap = 64;
    const char *p = path;

    if (absolute) {
        res[0] = '/';
        res[1] = '\0';
        len = 1;
    } else {
        res[0] = '\0';
    }
    while (*p) {
        const char *start;
        size_t clen;
        char *comp;
        char *cand;
        char *canon;
        int last;

        while (*p == '/') p++;
        if (!*p) break;
        start = p;
        while (*p && *p != '/') p++;
        clen = (size_t)(p - start);
        comp = cu_xstrndup(start, clen);
        /* Find if this is the last component (ignoring trailing slashes). */
        {
            const char *q = p;
            while (*q == '/') q++;
            last = (*q == '\0');
        }
        if (strcmp(comp, ".") == 0) {
            if (len == 0) {
                /* Keep "." so a leading "./" survives. */
                if (!last || true) {
                    append_comp(&res, &len, &cap, comp, clen);
                }
            }
            free(comp);
            continue;
        }
        if (strcmp(comp, "..") == 0) {
            /* Pop last component of the current canonical result. */
            if (len == 0) {
                append_comp(&res, &len, &cap, comp, clen);
            } else if (!(len == 1 && res[0] == '/')) {
                while (len > 0 && res[len - 1] != '/') len--;
                if (len > 0) {
                    if (len == 1 && res[0] == '/') { /* keep root */ }
                    else len--;
                }
                if (len == 0 && absolute) { res[0] = '/'; len = 1; }
                res[len] = '\0';
            }
            free(comp);
            continue;
        }
        /* Build candidate = res + "/" + comp. */
        cand = cu_xmalloc(len + clen + 2);
        if (len == 0) {
            memcpy(cand, comp, clen);
            cand[clen] = '\0';
        } else if (len == 1 && res[0] == '/') {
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
            if (last) {
                append_comp(&res, &len, &cap, comp, clen);
                free(cand);
                free(comp);
                continue;
            }
            /* A missing intermediate component: keep it lexically. */
            append_comp(&res, &len, &cap, comp, clen);
            free(cand);
            free(comp);
            continue;
        }
        {
            int e = errno;
            free(cand);
            free(comp);
            free(res);
            errno = e;
            return NULL;
        }
    }
    if (len == 0) {
        res[0] = '.';
        res[1] = '\0';
    }
    /* Strip trailing slash unless root. */
    while (len > 1 && res[len - 1] == '/') res[--len] = '\0';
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
    if (mode == 2) {
        res = realpath(argv[optind], NULL);
    } else if (mode == 1) {
        res = expand_path(argv[optind]);
        if (!res) {
            cu_error(0, errno, "%s", argv[optind]);
            return 1;
        }
    } else {
        res = realpath(argv[optind], NULL);
        if (!res) res = expand_path(argv[optind]);
    }
    if (!res || !*res) {
        free(res);
        cu_error(0, errno, "%s", argv[optind]);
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
