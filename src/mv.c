#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int force_flag, interactive_flag, status;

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

static int remove_tree(const char *path)
{
    struct stat st;
    if (lstat(path, &st) != 0) {
        cu_error(0, errno, "cannot remove '%s'", path);
        return -1;
    }
    if (S_ISDIR(st.st_mode)) {
        DIR *d = opendir(path);
        struct dirent *de;
        int rc = 0;
        char **kids = NULL;
        size_t nk = 0, kcap = 0, k;
        if (!d) {
            cu_error(0, errno, "cannot open directory '%s'", path);
            return -1;
        }
        errno = 0;
        while ((de = readdir(d)) != NULL) {
            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;
            if (nk == kcap) {
                kcap = kcap ? kcap * 2 : 16;
                kids = cu_xrealloc(kids, kcap * sizeof *kids);
            }
            kids[nk++] = join_path(path, de->d_name);
        }
        if (errno != 0) {
            cu_error(0, errno, "reading directory '%s'", path);
            rc = -1;
        }
        closedir(d);
        for (k = 0; k < nk; k++) {
            if (remove_tree(kids[k]) != 0) rc = -1;
            free(kids[k]);
        }
        free(kids);
        if (rc != 0) return rc;
        if (rmdir(path) != 0) {
            cu_error(0, errno, "cannot remove '%s'", path);
            return -1;
        }
        return 0;
    }
    if (unlink(path) != 0) {
        cu_error(0, errno, "cannot remove '%s'", path);
        return -1;
    }
    return 0;
}

static int copy_tree(const char *src, const char *dst, const struct stat *sst)
{
    if (S_ISLNK(sst->st_mode)) {
        size_t cap = 256;
        char *t;
        for (;;) {
            ssize_t n;
            t = cu_xmalloc(cap);
            n = readlink(src, t, cap);
            if (n < 0) { free(t); cu_error(0, errno, "readlink '%s'", src); return -1; }
            if ((size_t)n < cap) { t[n] = '\0'; break; }
            free(t); cap *= 2;
        }
        if (symlink(t, dst) != 0) { cu_error(0, errno, "symlink '%s'", dst); free(t); return -1; }
        free(t);
        return 0;
    }
    if (S_ISDIR(sst->st_mode)) {
        DIR *d;
        struct dirent *de;
        int rc = 0;
        char **names = NULL;
        size_t nn = 0, ncap = 0, k;
        if (mkdir(dst, (sst->st_mode & 0777) | 0700) != 0) {
            cu_error(0, errno, "mkdir '%s'", dst);
            return -1;
        }
        d = opendir(src);
        if (!d) { cu_error(0, errno, "opendir '%s'", src); return -1; }
        errno = 0;
        while ((de = readdir(d)) != NULL) {
            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;
            if (nn == ncap) {
                ncap = ncap ? ncap * 2 : 16;
                names = cu_xrealloc(names, ncap * sizeof *names);
            }
            names[nn++] = cu_xstrdup(de->d_name);
        }
        if (errno != 0) {
            cu_error(0, errno, "reading directory '%s'", src);
            rc = -1;
        }
        closedir(d);
        for (k = 0; k < nn; k++) {
            char *s2 = join_path(src, names[k]);
            char *d2 = join_path(dst, names[k]);
            struct stat cst;
            if (lstat(s2, &cst) != 0 || copy_tree(s2, d2, &cst) != 0) rc = -1;
            free(s2); free(d2); free(names[k]);
        }
        free(names);
        if (chown(dst, sst->st_uid, sst->st_gid) != 0) { /* best effort */ }
        if (chmod(dst, sst->st_mode & 07777) != 0) { /* best effort */ }
        {
            struct timespec ts[2];
            ts[0] = CU_ST_ATIM(sst); ts[1] = CU_ST_MTIM(sst);
            if (utimensat(AT_FDCWD, dst, ts, 0) != 0) { /* best effort */ }
        }
        return rc;
    }
    if (S_ISFIFO(sst->st_mode)) {
        if (mkfifo(dst, sst->st_mode & 0777) != 0) {
            cu_error(0, errno, "mkfifo '%s'", dst);
            return -1;
        }
        return 0;
    }
    if (S_ISREG(sst->st_mode)) {
        int sfd = open(src, O_RDONLY), dfd, rc = 0;
        char buf[65536];
        if (sfd < 0) { cu_error(0, errno, "open '%s'", src); return -1; }
        dfd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (dfd < 0) { cu_error(0, errno, "create '%s'", dst); close(sfd); return -1; }
        for (;;) {
            ssize_t n = read(sfd, buf, sizeof buf);
            if (n < 0) { if (errno == EINTR) continue; cu_error(0, errno, "read '%s'", src); rc = -1; break; }
            if (n == 0) break;
            if (cu_write_all(dfd, buf, (size_t)n) < 0) { cu_error(0, errno, "write '%s'", dst); rc = -1; break; }
        }
        close(sfd);
        if (fchown(dfd, sst->st_uid, sst->st_gid) != 0) { /* best effort */ }
        if (fchmod(dfd, sst->st_mode & 07777) != 0) { /* best effort */ }
        {
            struct timespec ts[2];
            ts[0] = CU_ST_ATIM(sst); ts[1] = CU_ST_MTIM(sst);
            if (futimens(dfd, ts) != 0) { /* best effort */ }
        }
        if (close(dfd) != 0) { cu_error(0, errno, "close '%s'", dst); rc = -1; }
        return rc;
    }
    cu_error(0, 0, "cannot move special file '%s'", src);
    return -1;
}

static int move_one(const char *src, const char *dst)
{
    struct stat sst, dstst;

    if (lstat(src, &sst) != 0) {
        cu_error(0, errno, "cannot stat '%s'", src);
        return -1;
    }
    if (lstat(dst, &dstst) == 0) {
        if (dstst.st_dev == sst.st_dev && dstst.st_ino == sst.st_ino) {
            cu_error(0, 0, "'%s' and '%s' are the same file", src, dst);
            return -1;
        }
        if (interactive_flag && !prompt_yes(dst)) return 0;
        if (S_ISDIR(sst.st_mode) && !S_ISDIR(dstst.st_mode)) {
            cu_error(0, ENOTDIR, "cannot overwrite non-directory '%s' with directory '%s'", dst, src);
            return -1;
        }
        if (!S_ISDIR(sst.st_mode) && S_ISDIR(dstst.st_mode)) {
            cu_error(0, EISDIR, "cannot overwrite directory '%s' with non-directory", dst);
            return -1;
        }
    }
    if (rename(src, dst) == 0) return 0;
    if (errno == EXDEV) {
        if (copy_tree(src, dst, &sst) != 0) return -1;
        if (remove_tree(src) != 0) return -1;
        return 0;
    }
    cu_error(0, errno, "cannot move '%s' to '%s'", src, dst);
    return -1;
}

int main(int argc, char **argv)
{
    int opt, i, nsrc;
    const char *target;
    int target_is_dir;
    struct stat tst;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "fi")) != -1) {
        switch (opt) {
        case 'f': force_flag = 1; interactive_flag = 0; break;
        case 'i': interactive_flag = 1; force_flag = 0; break;
        default: return 2;
        }
    }
    (void)force_flag;
    nsrc = argc - optind - 1;
    if (nsrc < 1) {
        cu_error(2, 0, "usage: mv [-fi] source_file target_file");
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
        if (target_is_dir) {
            char *bn = base_name(argv[i]);
            dst = join_path(target, bn);
            free(bn);
        } else {
            dst = cu_xstrdup(target);
        }
        if (move_one(argv[i], dst) != 0) status = 1;
        free(dst);
    }
    return status;
}
