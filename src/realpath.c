#include "cu.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct seen_link {
    dev_t dev;
    ino_t ino;
};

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

/* Expand a path when the last component may not exist (-E). Iterative:
 * a symbolic link component is read with readlink() and followed by
 * restarting the scan with the resulting path. A link already followed in
 * this chain means a loop, so return ELOOP. */
static char *expand_missing(const char *path)
{
    char *cur = cu_xstrdup(path);
    char *res = NULL;
    struct seen_link *seen = NULL;
    size_t nseen = 0, seen_cap = 0;

restart:
    free(res);
    res = NULL;
    {
        int absolute;
        size_t len = 0, cap = 64;
        const char *p;
        size_t plen;
        int trailing_slash;

        if (!*cur) {
            errno = ENOENT;
            goto fail;
        }
        plen = strlen(cur);
        trailing_slash = (plen > 0 && cur[plen - 1] == '/');
        absolute = (cur[0] == '/');
        if (absolute) {
            res = cu_xmalloc(2);
            res[0] = '/';
            res[1] = '\0';
            len = 1;
            cap = 2;
        } else {
            res = get_cwd();
            if (!res) goto fail;
            len = strlen(res);
            cap = len + 1;
        }

        p = cur;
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
            {
                struct stat lst;
                if (lstat(cand, &lst) == 0 && S_ISLNK(lst.st_mode)) {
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
                        char *next;
                        size_t tl = strlen(tgt);
                        size_t si;
                        for (si = 0; si < nseen; si++) {
                            if (seen[si].dev == lst.st_dev &&
                                seen[si].ino == lst.st_ino) {
                                free(tgt);
                                free(cand);
                                free(comp);
                                errno = ELOOP;
                                goto fail;
                            }
                        }
                        if (nseen == seen_cap) {
                            if (seen_cap > SIZE_MAX / 2) {
                                free(tgt);
                                free(cand);
                                free(comp);
                                errno = ENOMEM;
                                goto fail;
                            }
                            seen_cap = seen_cap ? seen_cap * 2 : 16;
                            seen = cu_xrealloc(seen, seen_cap * sizeof *seen);
                        }
                        seen[nseen].dev = lst.st_dev;
                        seen[nseen].ino = lst.st_ino;
                        nseen++;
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
                        free(cur);
                        cur = next;
                        goto restart;
                    }
                    if (rerr != EINVAL && rerr != ENOENT) {
                        free(cand);
                        free(comp);
                        errno = rerr;
                        goto fail;
                    }
                }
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
                    errno = ENOENT;
                    goto fail;
                }
                /* The last component does not exist and is not a link:
                 * append it lexically. */
                append_comp(&res, &len, &cap, comp, clen);
                free(cand);
                free(comp);
                break;
            } else {
                int e = errno;
                free(cand);
                free(comp);
                errno = e;
                goto fail;
            }
        }

        if (trailing_slash) {
            struct stat st;
            if (stat(res, &st) == 0 && !S_ISDIR(st.st_mode)) {
                errno = ENOTDIR;
                goto fail;
            }
        }
    }
    free(cur);
    free(seen);
    return res;

fail:
    {
        int e = errno;
        free(res);
        free(cur);
        free(seen);
        errno = e;
        return NULL;
    }
}

static void pop_lex(char *res, size_t *len)
{
    while (*len > 1 && res[*len - 1] == '/') (*len)--;
    while (*len > 0 && res[*len - 1] != '/') (*len)--;
    if (*len == 0) { res[0] = '/'; *len = 1; }
    if (*len > 1) (*len)--;
    res[*len] = '\0';
}

static char *lexical_abs(const char *path)
{
    char *abs;
    size_t cap;
    char *res;
    size_t len;
    const char *p;
    if (path[0] == '/') {
        abs = cu_xstrdup(path);
    } else {
        char *cwd = get_cwd();
        size_t cl, pl;
        if (!cwd) return NULL;
        cl = strlen(cwd); pl = strlen(path);
        abs = cu_xmalloc(cl + pl + 2);
        memcpy(abs, cwd, cl);
        abs[cl] = '/';
        memcpy(abs + cl + 1, path, pl + 1);
        free(cwd);
    }
    res = cu_xmalloc(64);
    cap = 64;
    res[0] = '/'; res[1] = '\0'; len = 1;
    p = abs;
    while (*p) {
        const char *s;
        size_t cl;
        while (*p == '/') p++;
        if (!*p) break;
        s = p;
        while (*p && *p != '/') p++;
        cl = (size_t)(p - s);
        if (cl == 1 && s[0] == '.') continue;
        if (cl == 2 && s[0] == '.' && s[1] == '.') { pop_lex(res, &len); continue; }
        if (len + cl + 3 > cap) {
            while (len + cl + 3 > cap) cap *= 2;
            res = cu_xrealloc(res, cap);
        }
        if (len > 1) res[len++] = '/';
        memcpy(res + len, s, cl);
        len += cl;
        res[len] = '\0';
    }
    free(abs);
    return res;
}

static char *rel_path(const char *path, const char *base)
{
    size_t bl = strlen(base), pl = strlen(path), common = 0, i = 0;
    size_t ups = 0;
    char *out;
    size_t olen = 0;
    while (bl > 1 && base[bl - 1] == '/') bl--;
    while (i < bl && i < pl && path[i] == base[i]) i++;
    if (i == bl && (pl == bl || path[i] == '/')) {
        common = i;
    } else {
        common = 0;
        for (i = 0; i < bl && i < pl; i++) {
            if (path[i] != base[i]) break;
            if (path[i] == '/') common = i + 1;
        }
        if (common == 0) return NULL;
    }
    for (i = common; i < bl; i++) if (base[i] == '/') ups++;
    if (i > common) ups++;
    out = cu_xmalloc(ups * 3 + (pl - common) + 4);
    for (i = 0; i < ups; i++) {
        if (olen) out[olen++] = '/';
        out[olen++] = '.'; out[olen++] = '.';
    }
    if (common < pl) {
        if (olen) out[olen++] = '/';
        if (path[common] == '/') common++;
        memcpy(out + olen, path + common, pl - common);
        olen += pl - common;
    }
    out[olen] = '\0';
    if (olen == 0) { strcpy(out, "."); }
    return out;
}

int main(int argc, char **argv)
{
    int opt, mode = 1; /* 1 = -E/default, 2 = -e, 3 = -m */
    int strip = 0, quiet = 0, zero = 0, status = 0, i;
    const char *rel_to = NULL, *rel_base = NULL;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "eEmLPqszR:B:")) != -1) {
        switch (opt) {
        case 'E': mode = 1; break;
        case 'e': mode = 2; break;
        case 'm': mode = 3; break;
        case 'L': case 'P': break;
        case 'q': quiet = 1; break;
        case 's': strip = 1; break;
        case 'z': zero = 1; break;
        case 'R': rel_to = optarg; break;
        case 'B': rel_base = optarg; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        cu_error(2, 0, "usage: realpath [OPTION]... FILE...");
        return 2;
    }
    for (i = optind; i < argc; i++) {
        char *res;
        if (strip) {
            res = lexical_abs(argv[i]);
        } else if (mode == 2) {
            res = realpath(argv[i], NULL);
        } else if (mode == 3) {
            res = realpath(argv[i], NULL);
            if (!res) res = lexical_abs(argv[i]);
        } else {
            res = expand_missing(argv[i]);
        }
        if (!res || !*res) {
            int e = errno ? errno : ENOENT;
            free(res);
            if (!quiet) cu_error(0, e, "%s", argv[i]);
            status = 1;
            continue;
        }
        if (rel_base) {
            char *rb = strip ? lexical_abs(rel_base) : realpath(rel_base, NULL);
            if (!rb) rb = cu_xstrdup(rel_base);
            if (!(strcmp(res, rb) == 0 || (strncmp(res, rb, strlen(rb)) == 0 && res[strlen(rb)] == '/'))) {
                free(rb);
                if (fputs(res, stdout) == EOF || putchar(zero ? '\0' : '\n') == EOF) status = 1;
                free(res);
                continue;
            }
            if (rel_to) { free(rb); rb = strip ? lexical_abs(rel_to) : realpath(rel_to, NULL); if (!rb) rb = cu_xstrdup(rel_to); }
            {
                char *r = rel_path(res, rb);
                if (r) { free(res); res = r; }
            }
            free(rb);
        } else if (rel_to) {
            char *rb = strip ? lexical_abs(rel_to) : realpath(rel_to, NULL);
            if (!rb) rb = cu_xstrdup(rel_to);
            {
                char *r = rel_path(res, rb);
                if (r) { free(res); res = r; }
            }
            free(rb);
        }
        if (fputs(res, stdout) == EOF || putchar(zero ? '\0' : '\n') == EOF) {
            cu_error(0, errno, "write error");
            free(res);
            return 1;
        }
        free(res);
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        return 1;
    }
    return status;
}
