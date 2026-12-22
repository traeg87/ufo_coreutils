#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int force_flag, interactive_flag, logical_flag;
static int backup_flag, no_target_dir, no_deref, directory_flag, relative_flag, verbose_flag;
static const char *suffix = "~";

static char *base_name(const char *path)
{
    const char *end = path + strlen(path);
    const char *start;
    while (end > path && end[-1] == '/') end--;
    if (end == path) return cu_xstrdup("/");
    start = end;
    while (start > path && start[-1] != '/') start--;
    return cu_xstrndup(start, (size_t)(end - start));
}

static char *join_path(const char *dir, const char *name)
{
    size_t dl = strlen(dir), nl = strlen(name);
    int slash = !(dl > 0 && dir[dl - 1] == '/');
    char *p = cu_xmalloc(dl + nl + 2);
    memcpy(p, dir, dl);
    if (slash) p[dl++] = '/';
    memcpy(p + dl, name, nl + 1);
    return p;
}

static int prompt_yes(const char *path)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int yes = 0;
    fprintf(stderr, "%s: overwrite '%s'? ", cu_prog, path);
    fflush(stderr);
    n = getline(&line, &cap, stdin);
    if (n > 0 && (line[0] == 'y' || line[0] == 'Y')) yes = 1;
    free(line);
    return yes;
}

static char *relative_link_target(const char *src, const char *dst)
{
    char *sabs, *pabs, *dircopy, *slash, *out;
    size_t sl, pl, common, i, ups = 0, olen = 0;
    if (!strchr(src, '/')) return cu_xstrdup(src);
    sabs = realpath(src, NULL);
    if (!sabs) return cu_xstrdup(src);
    dircopy = cu_xstrdup(dst);
    slash = strrchr(dircopy, '/');
    if (slash) {
        if (slash == dircopy) slash[1] = '\0';
        else *slash = '\0';
    } else {
        strcpy(dircopy, ".");
    }
    pabs = realpath(dircopy, NULL);
    free(dircopy);
    if (!pabs) { free(sabs); return cu_xstrdup(src); }
    sl = strlen(sabs); pl = strlen(pabs);
    i = 0;
    while (i < sl && i < pl && sabs[i] == pabs[i]) i++;
    common = 0;
    for (; i > 0; i--) if (sabs[i - 1] == '/') { common = i; break; }
    for (i = common; i < pl; i++) if (pabs[i] == '/') ups++;
    if (i > common) ups++;
    while (common < sl && sabs[common] == '/') common++;
    out = cu_xmalloc(ups * 3 + (sl - common) + 4);
    for (i = 0; i < ups; i++) {
        if (olen) out[olen++] = '/';
        out[olen++] = '.'; out[olen++] = '.';
    }
    if (common < sl) {
        if (olen) out[olen++] = '/';
        memcpy(out + olen, sabs + common, sl - common);
        olen += sl - common;
    }
    out[olen] = '\0';
    if (olen == 0) strcpy(out, ".");
    free(sabs);
    free(pabs);
    return out;
}

int main(int argc, char **argv)
{
    int opt, i, nsrc, status = 0, symbolic = 0, src_end;
    const char *target, *tdir = NULL;
    int target_is_dir;
    struct stat tst;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "fisLPbdFnrvTt:S:")) != -1) {
        switch (opt) {
        case 'f': force_flag = 1; interactive_flag = 0; break;
        case 'i': interactive_flag = 1; force_flag = 0; break;
        case 's': symbolic = 1; break;
        case 'L': logical_flag = 1; break;
        case 'P': logical_flag = 0; break;
        case 'b': backup_flag = 1; break;
        case 'S': suffix = optarg; break;
        case 'd':
        case 'F': directory_flag = 1; break;
        case 'n': no_deref = 1; break;
        case 'r': relative_flag = 1; break;
        case 'v': verbose_flag = 1; break;
        case 'T': no_target_dir = 1; break;
        case 't': tdir = optarg; break;
        default: return 2;
        }
    }
    (void)directory_flag;
    if (tdir) {
        if (stat(tdir, &tst) != 0 || !S_ISDIR(tst.st_mode)) {
            cu_error(0, ENOTDIR, "target '%s' is not a directory", tdir);
            return 1;
        }
        target = tdir;
        target_is_dir = 1;
        src_end = argc;
    } else {
        nsrc = argc - optind - 1;
        if (nsrc < 1) {
            cu_error(2, 0, "usage: ln [-fs] [-L|-P] target [linkname]");
            return 2;
        }
        target = argv[argc - 1];
        if (no_target_dir) target_is_dir = 0;
        else if (no_deref) target_is_dir = (lstat(target, &tst) == 0 && S_ISDIR(tst.st_mode));
        else target_is_dir = (stat(target, &tst) == 0 && S_ISDIR(tst.st_mode));
        if (nsrc > 1 && !target_is_dir) {
            cu_error(0, ENOTDIR, "target '%s' is not a directory", target);
            return 1;
        }
        src_end = argc - 1;
    }
    for (i = optind; i < src_end; i++) {
        char *dst;
        struct stat dstst;
        int exists;

        if (target_is_dir) {
            char *bn = base_name(argv[i]);
            dst = join_path(target, bn);
            free(bn);
        } else {
            dst = cu_xstrdup(target);
        }
        exists = (lstat(dst, &dstst) == 0);
        if (exists && backup_flag && !S_ISDIR(dstst.st_mode)) {
            char *bak = cu_xmalloc(strlen(dst) + strlen(suffix) + 1);
            strcpy(bak, dst);
            strcat(bak, suffix);
            if (rename(dst, bak) != 0) {
                cu_error(0, errno, "cannot backup '%s'", dst);
                free(bak);
                free(dst);
                status = 1;
                continue;
            }
            free(bak);
            exists = 0;
        }
        if (exists) {
            if (S_ISDIR(dstst.st_mode)) {
                cu_error(0, EEXIST, "cannot create link '%s': directory", dst);
                free(dst);
                status = 1;
                continue;
            }
            if (!symbolic) {
                struct stat sst;
                if (stat(argv[i], &sst) == 0 &&
                    sst.st_dev == dstst.st_dev && sst.st_ino == dstst.st_ino) {
                    cu_error(0, 0, "'%s' and '%s' are the same file", argv[i], dst);
                    free(dst);
                    status = 1;
                    continue;
                }
            }
            if (interactive_flag && !prompt_yes(dst)) {
                free(dst);
                continue;
            }
            if (force_flag || interactive_flag) {
                if (unlink(dst) != 0) {
                    cu_error(0, errno, "cannot remove '%s'", dst);
                    free(dst);
                    status = 1;
                    continue;
                }
                exists = 0;
            }
        }
        if (!exists) {
            int r;
            char *ltarget = NULL;
            if (symbolic) {
                ltarget = relative_flag ? relative_link_target(argv[i], dst)
                                        : cu_xstrdup(argv[i]);
                r = symlink(ltarget, dst);
            } else if (logical_flag) {
                char *resolved = realpath(argv[i], NULL);
                if (!resolved) {
                    cu_error(0, errno, "'%s' -> '%s'", dst, argv[i]);
                    status = 1;
                    free(dst);
                    continue;
                }
                r = linkat(AT_FDCWD, resolved, AT_FDCWD, dst, 0);
                if (r != 0) cu_error(0, errno, "'%s' -> '%s'", dst, argv[i]);
                free(resolved);
            } else {
                r = linkat(AT_FDCWD, argv[i], AT_FDCWD, dst, 0);
            }
            if (r != 0) {
                if (symbolic || !logical_flag) cu_error(0, errno, "'%s' -> '%s'", dst, argv[i]);
                status = 1;
            } else if (verbose_flag) {
                if (symbolic) printf("'%s' -> '%s'\n", dst, ltarget ? ltarget : argv[i]);
                else printf("'%s' => '%s'\n", dst, argv[i]);
            }
            free(ltarget);
        } else {
            cu_error(0, EEXIST, "failed to create link '%s': file exists", dst);
            status = 1;
        }
        free(dst);
    }
    return status;
}
