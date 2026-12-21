#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int force_flag, interactive_flag, logical_flag;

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

int main(int argc, char **argv)
{
    int opt, i, nsrc, status = 0, symbolic = 0;
    const char *target;
    int target_is_dir;
    struct stat tst;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "fisLP")) != -1) {
        switch (opt) {
        case 'f': force_flag = 1; interactive_flag = 0; break;
        case 'i': interactive_flag = 1; force_flag = 0; break;
        case 's': symbolic = 1; break;
        case 'L': logical_flag = 1; break;
        case 'P': logical_flag = 0; break;
        default: return 2;
        }
    }
    nsrc = argc - optind - 1;
    if (nsrc < 1) {
        cu_error(2, 0, "usage: ln [-fs] [-L|-P] target [linkname]");
        return 2;
    }
    target = argv[argc - 1];
    target_is_dir = (stat(target, &tst) == 0 && S_ISDIR(tst.st_mode));
    if (nsrc > 1 && !target_is_dir) {
        cu_error(0, ENOTDIR, "target '%s' is not a directory", target);
        return 1;
    }
    for (i = optind; i < argc - 1; i++) {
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
            if (symbolic) {
                r = symlink(argv[i], dst);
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
                if (!(logical_flag && !symbolic)) {
                    /* diagnostic already printed for the -L case */
                }
                if (symbolic || !logical_flag) cu_error(0, errno, "'%s' -> '%s'", dst, argv[i]);
                status = 1;
            }
        } else {
            cu_error(0, EEXIST, "failed to create link '%s': file exists", dst);
            status = 1;
        }
        free(dst);
    }
    return status;
}
