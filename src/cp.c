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
    int parents;
    int backup, no_clobber, link_mode, symbolic_link, update, verbose, one_file_system;
    const char *suffix;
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
    static char buf[65536];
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
static int backup_existing(const char *dst, const struct opts *o)
{
    const char *suf = o->suffix ? o->suffix : "~";
    char *bn;
    struct stat st;
    size_t n = strlen(dst) + strlen(suf) + 1;
    if (!o->backup) return 0;
    bn = cu_xmalloc(n);
    snprintf(bn, n, "%s%s", dst, suf);
    if (lstat(dst, &st) != 0) {
        int e = errno;
        free(bn);
        return e == ENOENT ? 0 : -1;
    }
    if (S_ISDIR(st.st_mode)) { free(bn); return 0; }
    if (unlink(bn) != 0 && errno != ENOENT) {
        cu_error(0, errno, "cannot remove '%s'", bn);
        free(bn);
        return -1;
    }
    if (rename(dst, bn) != 0) {
        cu_error(0, errno, "cannot backup '%s'", dst);
        free(bn);
        return -1;
    }
    free(bn);
    return 1;
}

static void print_verbose(const struct opts *o, const char *src, const char *dst, int backed)
{
    if (!o->verbose) return;
    if (backed) {
        const char *suf = o->suffix ? o->suffix : "~";
        printf("'%s' -> '%s' (backup: '%s%s')\n", src, dst, dst, suf);
    } else {
        printf("'%s' -> '%s'\n", src, dst);
    }
}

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
    if (o->no_clobber) return 1;
    if (S_ISDIR(dstst.st_mode)) {
        cu_error(0, EISDIR, "cannot overwrite directory '%s' with non-directory", dst);
        return -1;
    }
    if (o->interactive) {
        if (!prompt_yes("overwrite", dst)) return 1;
    }
    if (o->backup) {
        if (backup_existing(dst, o) < 0) return -1;
        *dest_existed = 0;
        return 0;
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

/* Resolve source entry, following symlinks per -H/-L/-P. */
static int resolve_entry(const char *src, const struct opts *o, int cmdline,
                         struct stat *sst, int *is_link)
{
    int follow;

    if (lstat(src, sst) != 0) {
        cu_error(0, errno, "cannot stat '%s'", src);
        return -1;
    }
    *is_link = S_ISLNK(sst->st_mode);
    if (*is_link) {
        if (o->follow == 'L') follow = 1;
        else if (o->follow == 'H') follow = cmdline;
        else if (o->follow == 'P') follow = 0;
        else follow = !o->recursive;
    } else {
        follow = 1;
    }
    if (follow && (*is_link || S_ISDIR(sst->st_mode) || o->follow == 'L' || o->follow == 'H')) {
        if (stat(src, sst) != 0) {
            cu_error(0, errno, "cannot stat '%s'", src);
            return -1;
        }
        *is_link = 0;
    }
    return 0;
}

/* Copy a non-directory entry. Returns 0 (or 1 when declined), -1 on error. */
static int copy_nondir(const char *src, const char *dst, const struct stat *sst,
                       int is_link, const struct opts *o, int *dest_existed_ret)
{
    int r;

    /* Destination checks when the source is not a directory. */
    {
        struct stat dstst;
        if (lstat(dst, &dstst) == 0) {
            if (S_ISDIR(dstst.st_mode)) {
                cu_error(0, EISDIR, "cannot overwrite directory '%s' with non-directory", dst);
                return -1;
            }
            if (S_ISREG(sst->st_mode) && S_ISREG(dstst.st_mode) &&
                dstst.st_dev == sst->st_dev && dstst.st_ino == sst->st_ino) {
                cu_error(0, 0, "'%s' and '%s' are the same file", src, dst);
                return -1;
            }
        }
    }

    if (o->link_mode || o->symbolic_link) {
        struct stat dstst;
        int existed = 0, had = (lstat(dst, &dstst) == 0);
        if (had && o->no_clobber) { *dest_existed_ret = 1; return 0; }
        if (had && o->update &&
            (dstst.st_mtim.tv_sec > sst->st_mtim.tv_sec ||
             (dstst.st_mtim.tv_sec == sst->st_mtim.tv_sec &&
              dstst.st_mtim.tv_nsec >= sst->st_mtim.tv_nsec))) {
            *dest_existed_ret = 1;
            return 0;
        }
        r = prepare_dest(dst, o, &existed);
        if (r != 0) return r < 0 ? -1 : 0;
        if (o->symbolic_link) {
            if (symlink(src, dst) != 0) {
                cu_error(0, errno, "cannot create symbolic link '%s'", dst);
                return -1;
            }
        } else if (link(src, dst) != 0) {
            cu_error(0, errno, "cannot create hard link '%s'", dst);
            return -1;
        }
        *dest_existed_ret = 0;
        print_verbose(o, src, dst, had && o->backup);
        return 0;
    }

    if (is_link) {
        char *target;
        size_t cap = 256;
        int existed = 0, had_before = 0;
        {
            struct stat bst;
            had_before = (lstat(dst, &bst) == 0);
        }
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
        if (had_before && o->update) {
            struct stat bst;
            if (lstat(dst, &bst) == 0 &&
                (bst.st_mtim.tv_sec > sst->st_mtim.tv_sec ||
                 (bst.st_mtim.tv_sec == sst->st_mtim.tv_sec &&
                  bst.st_mtim.tv_nsec >= sst->st_mtim.tv_nsec))) {
                free(target);
                *dest_existed_ret = 1;
                return 0;
            }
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
        print_verbose(o, src, dst, had_before && o->backup);
        return 0;
    }

    if (S_ISFIFO(sst->st_mode) || S_ISCHR(sst->st_mode) || S_ISBLK(sst->st_mode) || S_ISSOCK(sst->st_mode)) {
        if (o->recursive) {
            int existed = 0, had_before = 0;
            {
                struct stat bst;
                had_before = (lstat(dst, &bst) == 0);
            }
            r = prepare_dest(dst, o, &existed);
            if (r != 0) return r < 0 ? -1 : 0;
            if (S_ISFIFO(sst->st_mode)) {
                if (mkfifo(dst, sst->st_mode & 0777) != 0) {
                    cu_error(0, errno, "cannot create FIFO '%s'", dst);
                    return -1;
                }
            } else if (S_ISSOCK(sst->st_mode)) {
                cu_error(0, 0, "cannot copy socket '%s'", src);
                return -1;
            } else {
                if (mknod(dst, sst->st_mode, sst->st_rdev) != 0) {
                    cu_error(0, errno, "cannot create '%s'", dst);
                    return -1;
                }
            }
            if (o->preserve) {
                if (copy_metadata(dst, -1, sst, o) != 0) return -1;
            } else {
                chmod(dst, (sst->st_mode & 0777) & ~umask_val);
            }
            *dest_existed_ret = 0;
            print_verbose(o, src, dst, had_before && o->backup);
            return 0;
        }
        if (S_ISSOCK(sst->st_mode) || S_ISCHR(sst->st_mode) || S_ISBLK(sst->st_mode)) {
            cu_error(0, 0, "cannot copy special file '%s'", src);
            return -1;
        }
        /* FIFO without -R: copy the data stream. */
    }

    /* Regular file (or FIFO stream) copy. */
    {
        int sfd, dfd;
        int existed = 0, backed_up = 0;
        struct stat dstst;

        if (lstat(dst, &dstst) == 0) {
            if (o->no_clobber) { *dest_existed_ret = 1; return 0; }
            if (o->update &&
                (dstst.st_mtim.tv_sec > sst->st_mtim.tv_sec ||
                 (dstst.st_mtim.tv_sec == sst->st_mtim.tv_sec &&
                  dstst.st_mtim.tv_nsec >= sst->st_mtim.tv_nsec))) {
                *dest_existed_ret = 1;
                return 0;
            }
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
            if (o->backup) {
                if (backup_existing(dst, o) < 0) return -1;
                backed_up = 1;
            } else if (o->force) {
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
            if (copy_metadata(dst, dfd, sst, o) != 0) {
                close(dfd);
                return -1;
            }
        } else if (!existed) {
            if (fchmod(dfd, (sst->st_mode & 0777) & ~umask_val) != 0) {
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
        print_verbose(o, src, dst, backed_up);
        return 0;
    }
}

static int copy_entry(const char *src, const char *dst, const struct opts *o,
                      int cmdline, int *dest_existed_ret);

struct dirframe {
    char *src;
    char *dst;
    struct stat sst;
    int existed;
    int have_anc;
    char **names;
    size_t nnames;
    size_t idx;
    int rc;
};

/* Validate and open one directory for the iterative copy. Takes ownership of
 * copies of src/dst. Returns 0 on success, -1 on error. */
static int push_dir(struct dirframe *f, const char *src, const char *dst,
                    const struct stat *sst, const struct opts *o)
{
    size_t ai;
    struct stat dstst;
    int existed = 0;
    DIR *d;
    struct dirent *de;
    char **names = NULL;
    size_t nnames = 0, capnames = 0;

    f->rc = 0;
    f->have_anc = 0;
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
        if (o->verbose) printf("created directory '%s'\n", dst);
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
        f->rc = -1;
    }
    closedir(d);
    f->src = cu_xstrdup(src);
    f->dst = cu_xstrdup(dst);
    f->sst = *sst;
    f->existed = existed;
    f->have_anc = 1;
    f->names = names;
    f->nnames = nnames;
    f->idx = 0;
    return 0;
}

/* Iterative depth-first copy of one directory tree, no recursion on depth. */
static int copy_dir(const char *src, const char *dst, const struct stat *sst,
                    const struct opts *o, int *dest_existed)
{
    struct dirframe *stack = NULL;
    size_t nstack = 0, cap = 0;
    int result = 0;

    {
        struct dirframe first;
        if (push_dir(&first, src, dst, sst, o) != 0) return -1;
        cap = 8;
        stack = cu_xmalloc(cap * sizeof *stack);
        stack[nstack++] = first;
    }

    while (nstack > 0) {
        size_t top = nstack - 1;
        struct dirframe *f = &stack[top];

        if (f->idx < f->nnames) {
            char *name = f->names[f->idx];
            char *s2 = join_path(f->src, name);
            char *d2 = join_path(f->dst, name);
            struct stat cst;
            int clink, crc = 0, pushed = 0;

            f->names[f->idx] = NULL;
            f->idx++;
            free(name);
            if (resolve_entry(s2, o, 0, &cst, &clink) != 0) {
                crc = -1;
            } else if (o->one_file_system && cst.st_dev != sst->st_dev) {
                /* Skip entries on another file system. */
            } else if (S_ISDIR(cst.st_mode)) {
                if (!o->recursive) {
                    cu_error(0, EISDIR, "cannot copy directory '%s' without -R", s2);
                    crc = -1;
                } else {
                    struct dirframe nf;
                    if (push_dir(&nf, s2, d2, &cst, o) == 0) {
                        if (nstack == cap) {
                            cap *= 2;
                            stack = cu_xrealloc(stack, cap * sizeof *stack);
                        }
                        stack[nstack++] = nf;
                        pushed = 1;
                    } else {
                        crc = -1;
                    }
                }
            } else {
                int dummy = 0;
                if (copy_nondir(s2, d2, &cst, clink, o, &dummy) != 0) crc = -1;
            }
            free(s2);
            free(d2);
            if (!pushed && crc < 0) stack[top].rc = -1;
            continue;
        }

        {
            struct dirframe done = stack[top];
            size_t k;
            nstack--;
            if (done.have_anc && nanc > 0) nanc--;
            if (!done.existed) {
                if (o->preserve) {
                    if (copy_metadata(done.dst, -1, &done.sst, o) != 0) done.rc = -1;
                } else {
                    chmod(done.dst, (done.sst.st_mode & 0777) & ~umask_val);
                }
            }
            for (k = 0; k < done.nnames; k++) free(done.names[k]);
            free(done.names);
            free(done.src);
            free(done.dst);
            if (top == 0) {
                *dest_existed = done.existed ? 1 : 0;
                result = done.rc;
            } else if (done.rc != 0) {
                stack[nstack - 1].rc = -1;
            }
        }
    }
    free(stack);
    return result;
}

static int make_parent_dirs(const char *dst)
{
    char *tmp = cu_xstrdup(dst);
    char *p = tmp;
    int rc = 0;
    p = strrchr(tmp, '/');
    if (p && p != tmp) {
        *p = '\0';
        for (p = tmp + 1; *p; p++) {
            if (*p == '/') {
                *p = '\0';
                if (mkdir(tmp, 0777) != 0 && errno != EEXIST) {
                    cu_error(0, errno, "cannot create directory '%s'", tmp);
                    rc = -1;
                    *p = '/';
                    break;
                }
                *p = '/';
            }
        }
        if (rc == 0 && mkdir(tmp, 0777) != 0 && errno != EEXIST) {
            cu_error(0, errno, "cannot create directory '%s'", tmp);
            rc = -1;
        }
    }
    free(tmp);
    return rc;
}

static const char *strip_leading_path(const char *src)
{
    const char *p = src;
    for (;;) {
        while (*p == '/') p++;
        if (p[0] == '.' && p[1] == '/') { p += 2; continue; }
        break;
    }
    return p;
}

static int copy_entry(const char *src, const char *dst, const struct opts *o,
                      int cmdline, int *dest_existed_ret)
{
    struct stat sst;
    int is_link;

    if (resolve_entry(src, o, cmdline, &sst, &is_link) != 0) return -1;
    if (S_ISDIR(sst.st_mode)) {
        if (!o->recursive) {
            cu_error(0, EISDIR, "cannot copy directory '%s' without -R", src);
            return -1;
        }
        return copy_dir(src, dst, &sst, o, dest_existed_ret);
    }
    return copy_nondir(src, dst, &sst, is_link, o, dest_existed_ret);
}

int main(int argc, char **argv)
{
    int opt, i;
    struct opts o;
    const char *target = NULL, *target_opt = NULL;
    int nsrc, first, last, no_target_dir = 0;
    struct stat tst;
    int target_is_dir;

    cu_init(argv[0]);
    memset(&o, 0, sizeof o);
    while ((opt = getopt(argc, argv, "ab::dfHiLlnpPRrsS:t:TuvxXK::M::")) != -1) {
        switch (opt) {
        case 'a': o.recursive = 1; o.preserve = 1; o.follow = 'P'; break;
        case 'b': o.backup = 1; (void)optarg; break;
        case 'd': o.follow = 'P'; o.preserve = 1; break;
        case 'f': o.force = 1; break;
        case 'i': o.interactive = 1; break;
        case 'H': o.follow = 'H'; break;
        case 'L': o.follow = 'L'; break;
        case 'P': o.follow = 'P'; break;
        case 'p': o.preserve = 1; break;
        case 'R':
        case 'r': o.recursive = 1; break;
        case 'x': o.one_file_system = 1; break;
        case 'X': o.parents = 1; break;
        case 'l': o.link_mode = 1; break;
        case 's': o.symbolic_link = 1; break;
        case 'S': o.suffix = optarg; break;
        case 'n': o.no_clobber = 1; break;
        case 't': target_opt = optarg; break;
        case 'T': no_target_dir = 1; break;
        case 'u': o.update = 1; break;
        case 'v': o.verbose = 1; break;
        case 'K': /* --reflink: accepted; data copy is used */ (void)optarg; break;
        case 'M': /* --sparse: accepted */ (void)optarg; break;
        default: return 2;
        }
    }
    if (target_opt) {
        target = target_opt;
        first = optind; last = argc;
    } else {
        if (argc - optind < 2) {
            cu_error(2, 0, "usage: cp [-fipR] source_file target_file");
            return 2;
        }
        target = argv[argc - 1];
        first = optind; last = argc - 1;
    }
    nsrc = last - first;
    if (nsrc < 1) {
        cu_error(2, 0, "usage: cp [-fipR] source_file target_file");
        return 2;
    }
    if (no_target_dir && nsrc != 1) {
        cu_error(2, 0, "extra operand with -T");
        return 2;
    }
    umask_val = umask(0);
    umask(umask_val);
    target_is_dir = (stat(target, &tst) == 0 && S_ISDIR(tst.st_mode));
    if (target_opt && !target_is_dir) {
        cu_error(0, ENOTDIR, "target directory '%s' is not a directory", target);
        return 1;
    }
    if (no_target_dir) target_is_dir = 0;
    if (o.parents && !target_is_dir) {
        cu_error(0, 0, "with --parents, the destination must be a directory");
        return 1;
    }
    if (nsrc > 1 && !target_is_dir) {
        cu_error(0, ENOTDIR, "target '%s' is not a directory", target);
        return 1;
    }
    for (i = first; i < last; i++) {
        char *dst;
        int dummy = 0;
        if (o.parents) {
            const char *rel = strip_leading_path(argv[i]);
            if (!*rel) {
                cu_error(0, 0, "invalid source '%s'", argv[i]);
                status = 1;
                continue;
            }
            dst = join_path(target, rel);
            if (make_parent_dirs(dst) != 0) {
                status = 1;
                free(dst);
                continue;
            }
        } else if (target_is_dir) {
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
