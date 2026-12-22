#include "cu.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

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

static void append_comp(char **res, size_t *len, size_t *cap, const char *comp, size_t clen)
{
    size_t need = *len + clen + 3;
    if (need > *cap) {
        while (*cap < need) *cap *= 2;
        *res = cu_xrealloc(*res, *cap);
    }
    if (*len > 0 && (*res)[*len - 1] != '/') (*res)[(*len)++] = '/';
    memcpy(*res + *len, comp, clen);
    *len += clen;
    (*res)[*len] = '\0';
}

static void pop_comp(char *res, size_t *len)
{
    while (*len > 1 && res[*len - 1] == '/') (*len)--;
    while (*len > 0 && res[*len - 1] != '/') (*len)--;
    if (*len == 0) { res[0] = '/'; *len = 1; }
    if (*len > 1) (*len)--;
    res[*len] = '\0';
}

/* mode: 1 = -f (all but last exist), 2 = -e (all exist), 3 = -m (none need exist). */
static char *canon_path(const char *path, int mode)
{
    int absolute = path[0] == '/';
    char *res;
    size_t len, cap;
    const char *p = path;
    struct stat st;

    if (absolute) {
        res = cu_xmalloc(64);
        cap = 64;
        res[0] = '/'; res[1] = '\0';
        len = 1;
    } else {
        res = get_cwd();
        if (!res) return NULL;
        cap = len = strlen(res);
        cap += 64;
        res = cu_xrealloc(res, cap);
        while (len > 0 && res[len - 1] == '/') res[--len] = '\0';
        if (len == 0) { res[0] = '/'; res[1] = '\0'; len = 1; }
    }
    while (*p) {
        const char *start;
        size_t clen, plen;
        char *comp, *cand;
        int last;
        while (*p == '/') p++;
        if (!*p) break;
        start = p;
        while (*p && *p != '/') p++;
        clen = (size_t)(p - start);
        {
            const char *q = p;
            while (*q == '/') q++;
            last = *q == '\0';
        }
        comp = cu_xstrndup(start, clen);
        if (strcmp(comp, ".") == 0) { free(comp); continue; }
        if (strcmp(comp, "..") == 0) { pop_comp(res, &len); free(comp); continue; }
        plen = len;
        cand = cu_xmalloc(plen + clen + 2);
        memcpy(cand, res, plen);
        {
            size_t cpos = plen;
            if (cpos == 0 || cand[cpos - 1] != '/') cand[cpos++] = '/';
            memcpy(cand + cpos, comp, clen);
            cand[cpos + clen] = '\0';
        }
        if (lstat(cand, &st) == 0) {
            char *rp = realpath(cand, NULL);
            if (rp) {
                free(res);
                res = rp;
                len = strlen(res);
                cap = len + 64;
                res = cu_xrealloc(res, cap);
            } else if (errno == ENOENT && mode == 3) {
                if (S_ISLNK(st.st_mode)) {
                    size_t tcap = 256;
                    char *tgt = NULL;
                    for (;;) {
                        ssize_t n;
                        tgt = cu_xmalloc(tcap);
                        n = readlink(cand, tgt, tcap);
                        if (n < 0) { free(tgt); tgt = NULL; break; }
                        if ((size_t)n < tcap) { tgt[n] = '\0'; break; }
                        free(tgt); tgt = NULL; tcap *= 2;
                    }
                    if (tgt) {
                        char *next;
                        if (tgt[0] == '/') {
                            next = cu_xstrdup(tgt);
                        } else {
                            next = cu_xmalloc(len + strlen(tgt) + 2);
                            memcpy(next, res, len);
                            next[len] = '/';
                            strcpy(next + len + 1, tgt);
                        }
                        free(tgt);
                        free(cand);
                        free(comp);
                        free(res);
                        {
                            const char *restp = p;
                            size_t rl = strlen(next);
                            char *full = cu_xmalloc(rl + strlen(restp) + 2);
                            strcpy(full, next);
                            if (*restp) { strcat(full, "/"); strcat(full, restp); }
                            free(next);
                            {
                                char *out = canon_path(full, mode);
                                free(full);
                                return out;
                            }
                        }
                    }
                }
                append_comp(&res, &len, &cap, comp, clen);
            } else {
                int e = errno;
                free(cand); free(comp); free(res);
                errno = e;
                return NULL;
            }
        } else if (errno == ENOENT) {
            if (mode == 2 || (mode == 1 && !last)) {
                free(cand); free(comp); free(res);
                errno = ENOENT;
                return NULL;
            }
            append_comp(&res, &len, &cap, comp, clen);
        } else {
            int e = errno;
            free(cand); free(comp); free(res);
            errno = e;
            return NULL;
        }
        free(cand);
        free(comp);
    }
    return res;
}

static int print_value(const char *s, char term, int add_term)
{
    size_t n = strlen(s);
    if (cu_write_all(STDOUT_FILENO, s, n) < 0) return -1;
    if (add_term && cu_write_all(STDOUT_FILENO, &term, 1) < 0) return -1;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, newline = 1, zero = 0, quiet = 0, verbose = 0, mode = 0;
    int status = 0, i, add_term;
    char term;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "femnqsvz")) != -1) {
        switch (opt) {
        case 'f': mode = 1; break;
        case 'e': mode = 2; break;
        case 'm': mode = 3; break;
        case 'n': newline = 0; break;
        case 'q': quiet = 1; break;
        case 's': quiet = 1; break;
        case 'v': verbose = 1; break;
        case 'z': zero = 1; newline = 0; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        cu_error(2, 0, "usage: readlink [OPTION]... FILE...");
        return 2;
    }
    add_term = zero || newline;
    term = zero ? '\0' : '\n';
    for (i = optind; i < argc; i++) {
        const char *path = argv[i];
        if (mode) {
            char *out = canon_path(path, mode);
            if (!out) {
                if (verbose && !quiet) cu_error(0, errno, "%s", path);
                status = 1;
                continue;
            }
            if (print_value(out, term, add_term) != 0) {
                cu_error(0, errno, "write error");
                free(out);
                return 1;
            }
            free(out);
        } else {
            size_t cap = 256;
            char *buf = NULL;
            for (;;) {
                ssize_t n;
                buf = cu_xmalloc(cap);
                n = readlink(path, buf, cap);
                if (n < 0) {
                    if (verbose && !quiet) cu_error(0, errno, "%s", path);
                    free(buf);
                    status = 1;
                    break;
                }
                if ((size_t)n < cap) {
                    buf[n] = '\0';
                    if (print_value(buf, term, add_term) != 0) {
                        cu_error(0, errno, "write error");
                        free(buf);
                        return 1;
                    }
                    free(buf);
                    break;
                }
                free(buf);
                buf = NULL;
                if (cap > (size_t)-1 / 2) {
                    cu_error(0, ENAMETOOLONG, "%s", path);
                    status = 1;
                    break;
                }
                cap *= 2;
            }
        }
    }
    return status;
}
