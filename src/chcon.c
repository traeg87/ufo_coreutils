#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

static const char *xattr_name = "security.selinux";

static char *get_context_path(const char *path, int deref)
{
    ssize_t n;
    char *buf;
    if (deref) n = getxattr(path, xattr_name, NULL, 0);
    else n = lgetxattr(path, xattr_name, NULL, 0);
    if (n < 0) return NULL;
    buf = cu_xmalloc((size_t)n + 2);
    if (deref) n = getxattr(path, xattr_name, buf, (size_t)n);
    else n = lgetxattr(path, xattr_name, buf, (size_t)n);
    if (n < 0) { free(buf); return NULL; }
    while (n > 0 && buf[n - 1] == '\0') n--;
    buf[n] = '\0';
    return buf;
}

static int set_context_path(const char *path, const char *ctx, int deref)
{
    ssize_t rc;
    if (deref) rc = setxattr(path, xattr_name, ctx, strlen(ctx), 0);
    else rc = lsetxattr(path, xattr_name, ctx, strlen(ctx), 0);
    return rc == 0 ? 0 : -1;
}

static char *modify_context(const char *base, const char *user, const char *role,
                            const char *type, const char *range)
{
    char *copy = cu_xstrdup(base);
    char *parts[4];
    char *p = copy, *c;
    int n = 0;
    char *res;
    size_t need = strlen(base) + strlen(user ? user : "") + strlen(role ? role : "") +
                  strlen(type ? type : "") + strlen(range ? range : "") + 16;
    parts[n++] = p;
    while ((c = strchr(p, ':')) != NULL && n < 4) {
        *c = '\0';
        parts[n++] = c + 1;
        p = c + 1;
    }
    {
        const char *u = user ? user : (n > 0 ? parts[0] : "");
        const char *r = role ? role : (n > 1 ? parts[1] : "");
        const char *t = type ? type : (n > 2 ? parts[2] : "");
        const char *rg = range ? range : (n > 3 ? parts[3] : "");
        res = cu_xmalloc(need);
        if (rg && *rg) snprintf(res, need, "%s:%s:%s:%s", u, r, t, rg);
        else snprintf(res, need, "%s:%s:%s", u, r, t);
    }
    free(copy);
    return res;
}

struct opts {
    int deref;
    int recursive;
    int verbose;
    int traverse; /* 0 P, 1 H, 2 L */
    int preserve_root;
    const char *user, *role, *type, *range, *ref;
};

static int apply_one(const char *path, const char *fixed, const struct opts *o,
                     int follow_deref)
{
    char *target = NULL;
    char *ctx = NULL;
    int deref = follow_deref && o->deref;
    int rc = 0;
    if (fixed) {
        ctx = cu_xstrdup(fixed);
    } else {
        char *base = NULL;
        if (o->ref) {
            base = get_context_path(o->ref, 1);
            if (!base) {
                cu_error(0, errno, "%s", o->ref);
                return 1;
            }
        } else {
            base = get_context_path(path, deref);
            if (!base) {
                cu_error(0, errno, "%s", path);
                return 1;
            }
        }
        ctx = modify_context(base, o->user, o->role, o->type, o->range);
        free(base);
    }
    if (set_context_path(path, ctx, deref) != 0) {
        cu_error(0, errno, "%s", path);
        rc = 1;
    } else if (o->verbose) {
        fprintf(stderr, "%s: context of '%s' changed to '%s'\n", cu_prog, path, ctx);
    }
    free(ctx);
    free(target);
    return rc;
}

static int walk(const char *path, const char *fixed, const struct opts *o,
                int depth)
{
    struct stat st;
    int rc = 0;
    int deref = o->traverse == 2 || (depth == 0 && o->traverse == 1);
    if (depth > 256) {
        cu_error(0, 0, "%s: too many levels of symbolic links", path);
        return 1;
    }
    memset(&st, 0, sizeof st);
    if ((deref ? stat(path, &st) : lstat(path, &st)) != 0) {
        return apply_one(path, fixed, o, 1);
    }
    rc |= apply_one(path, fixed, o, deref);
    if (!S_ISDIR(st.st_mode)) return rc;
    {
        DIR *d = opendir(path);
        struct dirent *de;
        if (!d) {
            cu_error(0, errno, "%s", path);
            return 1;
        }
        while ((de = readdir(d)) != NULL) {
            char *child;
            struct stat cst;
            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;
            {
                size_t len = strlen(path) + strlen(de->d_name) + 2;
                child = cu_xmalloc(len);
                snprintf(child, len, "%s/%s", path, de->d_name);
            }
            if (lstat(child, &cst) == 0 && S_ISLNK(cst.st_mode) && !(o->traverse == 2)) {
                rc |= apply_one(child, fixed, o, 0);
            } else if (lstat(child, &cst) == 0 && S_ISDIR(cst.st_mode)) {
                rc |= walk(child, fixed, o, depth + 1);
            } else {
                rc |= apply_one(child, fixed, o, deref);
            }
            free(child);
        }
        closedir(d);
    }
    return rc;
}

int main(int argc, char **argv)
{
    int opt;
    struct opts o;
    int i, status = 0, nfiles;
    const char *fixed = NULL;
    const char *ref = NULL;
    memset(&o, 0, sizeof o);
    o.deref = 1;
    o.traverse = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "hRvu:r:t:l:HLPDF:S:N")) != -1) {
        switch (opt) {
        case 'h': o.deref = 0; break;
        case 'D': o.deref = 1; break;
        case 'R': o.recursive = 1; break;
        case 'v': o.verbose = 1; break;
        case 'u': o.user = optarg; break;
        case 'r': o.role = optarg; break;
        case 't': o.type = optarg; break;
        case 'l': o.range = optarg; break;
        case 'H': o.traverse = 1; break;
        case 'L': o.traverse = 2; break;
        case 'P': o.traverse = 0; break;
        case 'F': ref = optarg; break;
        case 'S': o.preserve_root = 1; break;
        case 'N': o.preserve_root = 0; break;
        default: return 1;
        }
    }
    o.ref = ref;
    if (optind >= argc) {
        cu_error(0, 0, "missing operand");
        return 1;
    }
    nfiles = argc - optind;
    if (!ref && !o.user && !o.role && !o.type && !o.range) {
        if (nfiles < 2) {
            cu_error(0, 0, "missing operand");
            return 1;
        }
        fixed = argv[optind];
        i = optind + 1;
    } else {
        i = optind;
    }
    for (; i < argc; i++) {
        const char *path = argv[i];
        if (o.preserve_root && o.recursive && strcmp(path, "/") == 0) {
            cu_error(0, 0, "it is dangerous to operate recursively on '/'");
            status = 1;
            continue;
        }
        if (o.recursive) {
            status |= walk(path, fixed, &o, 0);
        } else {
            status |= apply_one(path, fixed, &o, 1);
        }
    }
    return status;
}
