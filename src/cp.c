#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct opts {
    int recursive;
    int preserve;
    int force;
    int interactive;
    char follow; /* 0 = default, 'H', 'L', 'P' */
};

static mode_t umask_val;
static int status;

struct devino { dev_t dev; ino_t ino; };
static struct devino *anc;
static size_t nanc, capanc;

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

static int prompt_yes(const char *what, const char *path)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int yes = 0;

    fprintf(stderr, "%s: %s '%s'? ", cu_prog, what, path);
    fflush(stderr);
    n = getline(&line, &cap, stdin);
    if (n > 0 && (line[0] == 'y' || line[0] == 'Y')) yes = 1;
    free(line);
    return yes;
}

static int copy_data(int sfd, int dfd)
{
    char buf[65536];
    for (;;) {
        ssize_t n = read(sfd, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) break;
        if (cu_write_all(dfd, buf, (size_t)n) < 0) return -1;
    }
    return 0;
}

/* Remove an existing non-directory destination when overwrite is allowed. */
static int prepare_dest(const char *dst, const struct opts *o, int *dest_existed)
{
    struct stat dstst;
    *dest_existed = 0;
    if (lstat(dst, &dstst) != 0) {
        if (errno == ENOENT) return 0;
        cu_error(0, errno, "'%s'", dst);
        return -1;
    }
    *dest_existed = 1;
    if (S_ISDIR(dstst.st_mode)) {
        cu_error(0, EISDIR, "cannot overwrite directory '%s' with non-directory", dst);
        return -1;
    }
    if (o->interactive) {
        if (!prompt_yes("overwrite", dst)) return 1;
    }
    if (unlink(dst) != 0) {
        cu_error(0, errno, "cannot remove '%s'", dst);
        return -1;
    }
    *dest_existed = 0;
    return 0;
}

static int copy_metadata(const char *dst, int fd, const struct stat *sst, const struct opts *o)
{
    if (!o->preserve) return 0;
    if (fd >= 0) {
        if (fchown(fd, sst->st_uid, sst->st_gid) != 0) { /* best effort */ }
        if (fchmod(fd, sst->st_mode & 07777) != 0) { /* best effort */ }
        {
            struct timespec ts[2];
            ts[0] = CU_ST_ATIM(sst);
            ts[1] = CU_ST_MTIM(sst);
            if (futimens(fd, ts) != 0) { /* best effort */ }
        }
    } else {
        if (chown(dst, sst->st_uid, sst->st_gid) != 0) { /* best effort */ }
        if (chmod(dst, sst->st_mode & 07777) != 0) {
            cu_error(0, errno, "preserving permissions for '%s'", dst);
            return -1;
        }
        {
            struct timespec ts[2];
            ts[0] = CU_ST_ATIM(sst);
            ts[1] = CU_ST_MTIM(sst);
            if (utimensat(AT_FDCWD, dst, ts, 0) != 0) {
                cu_error(0, errno, "preserving times for '%s'", dst);
                return -1;
            }
        }
    }
    return 0;
}

static int copy_entry(const char *src, const char *dst, const struct opts *o, int cmdline, int *dest_existed_ret);

/* Return 1 when path is dir or is inside dir (an existing ancestor matches). */
static int path_inside_dir(const char *path, const struct stat *dir)
{
    char *p = cu_xstrdup(path);
    int found = 0;
    for (;;) {
        struct stat st;
        size_t n;
        char *slash;
        if (stat(p, &st) == 0 && st.st_dev == dir->st_dev && st.st_ino == dir->st_ino) {
            found = 1;
            break;
        }
        n = strlen(p);
        while (n > 1 && p[n - 1] == '/') p[--n] = '\0';
        slash = strrchr(p, '/');
        if (!slash) {
            if (strcmp(p, ".") != 0) {
                free(p);
                p = cu_xstrdup(".");
                continue;
            }
            break;
        }
        if (slash == p) {
            if (p[1] == '\0') break;
            p[1] = '\0';
        } else {
            *slash = '\0';
        }
    }
    free(p);
    return found;
}

static int copy_dir(const char *src, const char *dst, const struct stat *sst,
                    const struct opts *o, int *dest_existed)
{
    DIR *d;
    struct dirent *de;
    int rc = 0;
    int existed = 0;
    struct stat dstst;
    size_t ai;

    for (ai = 0; ai < nanc; ai++) {
        if (anc[ai].dev == sst->st_dev && anc[ai].ino == sst->st_ino) {
            cu_error(0, ELOOP, "cannot copy cyclic symbolic link '%s'", src);
            return -1;
        }
    }
    if (path_inside_dir(dst, sst)) {
        cu_error(0, 0, "cannot copy directory '%s' into itself, '%s'", src, dst);
        return -1;
    }
    if (lstat(dst, &dstst) == 0) {
        if (S_ISDIR(dstst.st_mode)) {
            if (dstst.st_dev == sst->st_dev && dstst.st_ino == sst->st_ino) {
                cu_error(0, 0, "'%s' and '%s' are the same file", src, dst);
                return -1;
            }
            existed = 1;
        } else {
            cu_error(0, ENOTDIR, "cannot overwrite non-directory '%s' with directory '%s'", dst, src);
            return -1;
        }
    } else if (errno != ENOENT) {
        cu_error(0, errno, "'%s'", dst);
        return -1;
    }
    if (!existed) {
        mode_t m = (sst->st_mode & 0777) | 0700;
        if (mkdir(dst, m) != 0) {
            cu_error(0, errno, "cannot create directory '%s'", dst);
            return -1;
        }
    }
    if (nanc == capanc) {
        capanc = capanc ? capanc * 2 : 16;
        anc = cu_xrealloc(anc, capanc * sizeof *anc);
    }
    anc[nanc].dev = sst->st_dev;
    anc[nanc].ino = sst->st_ino;
    nanc++;
    d = opendir(src);
    if (!d) {
        cu_error(0, errno, "cannot open directory '%s'", src);
        nanc--;
        return -1;
    }
    {
        char **names = NULL;
        size_t nnames = 0, capnames = 0, k;
        errno = 0;
        while ((de = readdir(d)) != NULL) {
            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;
            if (nnames == capnames) {
                capnames = capnames ? capnames * 2 : 16;
                names = cu_xrealloc(names, capnames * sizeof *names);
            }
            names[nnames++] = cu_xstrdup(de->d_name);
        }
        if (errno != 0) {
            cu_error(0, errno, "reading directory '%s'", src);
            rc = -1;
        }
        closedir(d);
        for (k = 0; k < nnames; k++) {
            char *s2 = join_path(src, names[k]);
            char *d2 = join_path(dst, names[k]);
            int dummy = 0;
            if (copy_entry(s2, d2, o, 0, &dummy) != 0) rc = -1;
            free(s2);
            free(d2);
            free(names[k]);
        }
        free(names);
    }
    nanc--;
    if (!existed) {
        if (o->preserve) {
            if (copy_metadata(dst, -1, sst, o) != 0) rc = -1;
        } else {
            chmod(dst, (sst->st_mode & 0777) & ~umask_val);
        }
        *dest_existed = 0;
    } else {
        *dest_existed = 1;
    }
    return rc;
}

static int copy_entry(const char *src, const char *dst, const struct opts *o, int cmdline, int *dest_existed_ret)
{
    struct stat sst;
    int is_link;
    int follow;
    int r;

    if (lstat(src, &sst) != 0) {
        cu_error(0, errno, "cannot stat '%s'", src);
        return -1;
    }
    is_link = S_ISLNK(sst.st_mode);
    if (is_link) {
        if (o->follow == 'L') follow = 1;
        else if (o->follow == 'H') follow = cmdline;
        else if (o->follow == 'P') follow = 0;
        else follow = !o->recursive;
    } else {
        follow = 1;
    }
    if (follow && (is_link || S_ISDIR(sst.st_mode) || o->follow == 'L' || o->follow == 'H')) {
        if (stat(src, &sst) != 0) {
            cu_error(0, errno, "cannot stat '%s'", src);
            return -1;
        }
        is_link = 0;
    }

    if (S_ISDIR(sst.st_mode)) {
        if (!o->recursive) {
            cu_error(0, EISDIR, "cannot copy directory '%s' without -R", src);
            return -1;
        }
        return copy_dir(src, dst, &sst, o, dest_existed_ret);
    }

    /* Destination checks when the source is not a directory. */
    {
        struct stat dstst;
        if (lstat(dst, &dstst) == 0) {
            if (S_ISDIR(dstst.st_mode)) {
                cu_error(0, EISDIR, "cannot overwrite directory '%s' with non-directory", dst);
                return -1;
            }
            if (S_ISREG(sst.st_mode) && S_ISREG(dstst.st_mode) &&
                dstst.st_dev == sst.st_dev && dstst.st_ino == sst.st_ino) {
                cu_error(0, 0, "'%s' and '%s' are the same file", src, dst);
                return -1;
            }
        }
    }

    if (is_link) {
        char *target;
        size_t cap = 256;
        int existed = 0;
        for (;;) {
            ssize_t n;
            target = cu_xmalloc(cap);
            n = readlink(src, target, cap);
            if (n < 0) {
                cu_error(0, errno, "cannot readlink '%s'", src);
                free(target);
                return -1;
            }
            if ((size_t)n < cap) {
                target[n] = '\0';
                break;
            }
            free(target);
            cap *= 2;
        }
        r = prepare_dest(dst, o, &existed);
        if (r != 0) {
            free(target);
            return r < 0 ? -1 : 0;
        }
        if (symlink(target, dst) != 0) {
            cu_error(0, errno, "cannot create symbolic link '%s'", dst);
            free(target);
            return -1;
        }
        free(target);
        *dest_existed_ret = 0;
        return 0;
    }

    if (S_ISFIFO(sst.st_mode) || S_ISCHR(sst.st_mode) || S_ISBLK(sst.st_mode) || S_ISSOCK(sst.st_mode)) {
        if (o->recursive) {
            int existed = 0;
            r = prepare_dest(dst, o, &existed);
            if (r != 0) return r < 0 ? -1 : 0;
            if (S_ISFIFO(sst.st_mode)) {
                if (mkfifo(dst, sst.st_mode & 0777) != 0) {
                    cu_error(0, errno, "cannot create FIFO '%s'", dst);
                    return -1;
                }
            } else if (S_ISSOCK(sst.st_mode)) {
                cu_error(0, 0, "cannot copy socket '%s'", src);
                return -1;
            } else {
                if (mknod(dst, sst.st_mode, sst.st_rdev) != 0) {
                    cu_error(0, errno, "cannot create '%s'", dst);
                    return -1;
                }
            }
            if (o->preserve) {
                if (copy_metadata(dst, -1, &sst, o) != 0) return -1;
            } else {
                chmod(dst, (sst.st_mode & 0777) & ~umask_val);
            }
            *dest_existed_ret = 0;
            return 0;
        }
        if (S_ISSOCK(sst.st_mode) || S_ISCHR(sst.st_mode) || S_ISBLK(sst.st_mode)) {
            cu_error(0, 0, "cannot copy special file '%s'", src);
            return -1;
        }
        /* FIFO without -R: copy the data stream. */
    }

    /* Regular file (or FIFO stream) copy. */
    {
        int sfd, dfd;
        int existed = 0;
        struct stat dstst;

        if (lstat(dst, &dstst) == 0) {
            if (S_ISLNK(dstst.st_mode) && !o->force) {
                struct stat tst;
                if (stat(dst, &tst) != 0) {
                    cu_error(0, ENOENT, "not writing through dangling symlink '%s'", dst);
                    return -1;
                }
            }
            if (o->interactive && !prompt_yes("overwrite", dst)) {
                *dest_existed_ret = 1;
                return 0;
            }
            if (o->force) {
                if (unlink(dst) != 0) {
                    cu_error(0, errno, "cannot remove '%s'", dst);
                    return -1;
                }
            }
        }
        existed = (lstat(dst, &dstst) == 0);

        sfd = open(src, O_RDONLY);
        if (sfd < 0) {
            cu_error(0, errno, "cannot open '%s'", src);
            return -1;
        }
        dfd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (dfd < 0) {
            cu_error(0, errno, "cannot create '%s'", dst);
            close(sfd);
            return -1;
        }
        if (copy_data(sfd, dfd) != 0) {
            cu_error(0, errno, "%s", dst);
            close(sfd);
            close(dfd);
            return -1;
        }
        if (close(sfd) != 0) {
            cu_error(0, errno, "read error on '%s'", src);
            close(dfd);
            return -1;
        }
        if (o->preserve) {
            if (copy_metadata(dst, dfd, &sst, o) != 0) {
                close(dfd);
                return -1;
            }
        } else if (!existed) {
            if (fchmod(dfd, (sst.st_mode & 0777) & ~umask_val) != 0) {
                cu_error(0, errno, "setting permissions for '%s'", dst);
                close(dfd);
                return -1;
            }
        }
        if (close(dfd) != 0) {
            cu_error(0, errno, "write error on '%s'", dst);
            return -1;
        }
        *dest_existed_ret = existed;
        return 0;
    }
}

int main(int argc, char **argv)
{
    int opt, i;
    struct opts o;
    const char *target;
    int nsrc;
    struct stat tst;
    int target_is_dir;

    cu_init(argv[0]);
    memset(&o, 0, sizeof o);
    while ((opt = getopt(argc, argv, "fHiLpPRr")) != -1) {
        switch (opt) {
        case 'f': o.force = 1; break;
        case 'i': o.interactive = 1; break;
        case 'H': o.follow = 'H'; break;
        case 'L': o.follow = 'L'; break;
        case 'P': o.follow = 'P'; break;
        case 'p': o.preserve = 1; break;
        case 'R':
        case 'r': o.recursive = 1; break;
        default: return 2;
        }
    }
    nsrc = argc - optind - 1;
    if (nsrc < 1) {
        cu_error(2, 0, "usage: cp [-fipR] source_file target_file");
        return 2;
    }
    umask_val = umask(0);
    umask(umask_val);
    target = argv[argc - 1];
    target_is_dir = (stat(target, &tst) == 0 && S_ISDIR(tst.st_mode));
    if (nsrc > 1 && !target_is_dir) {
        cu_error(0, ENOTDIR, "target '%s' is not a directory", target);
        return 1;
    }
    for (i = optind; i < argc - 1; i++) {
        char *dst;
        int dummy = 0;
        if (target_is_dir) {
            char *bn = base_name(argv[i]);
            dst = join_path(target, bn);
            free(bn);
        } else {
            dst = cu_xstrdup(target);
        }
        if (copy_entry(argv[i], dst, &o, 1, &dummy) != 0) status = 1;
        free(dst);
    }
    free(anc);
    return status;
}
