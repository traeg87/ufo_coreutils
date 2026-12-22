#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int force_flag, interactive_flag, status;
static int backup_flag, no_clobber, no_target_dir, update_flag, verbose_flag;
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

struct rmframe {
    char *path;
    char **kids;
    size_t nk;
    size_t idx;
    int rc;
};

/* Iterative depth-first removal of one tree, no recursion on depth. */
static int remove_tree(const char *root)
{
    struct rmframe *stack = NULL;
    size_t nstack = 0, cap = 0;
    struct rmframe first;
    struct stat st;
    DIR *d;
    struct dirent *de;
    char **kids = NULL;
    size_t nk = 0, kcap = 0;

    if (lstat(root, &st) != 0) {
        cu_error(0, errno, "cannot remove '%s'", root);
        return -1;
    }
    if (!S_ISDIR(st.st_mode)) {
        if (unlink(root) != 0) {
            cu_error(0, errno, "cannot remove '%s'", root);
            return -1;
        }
        return 0;
    }
    d = opendir(root);
    if (!d) {
        cu_error(0, errno, "cannot open directory '%s'", root);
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
        kids[nk++] = join_path(root, de->d_name);
    }
    if (errno != 0) {
        cu_error(0, errno, "reading directory '%s'", root);
        status = 1;
    }
    closedir(d);
    first.path = cu_xstrdup(root);
    first.kids = kids;
    first.nk = nk;
    first.idx = 0;
    first.rc = 0;
    cap = 8;
    stack = cu_xmalloc(cap * sizeof *stack);
    stack[nstack++] = first;

    while (nstack > 0) {
        size_t top = nstack - 1;
        struct rmframe *f = &stack[top];
        if (f->idx < f->nk) {
            char *child = f->kids[f->idx];
            struct stat cst;
            f->kids[f->idx] = NULL;
            f->idx++;
            if (lstat(child, &cst) != 0) {
                cu_error(0, errno, "cannot remove '%s'", child);
                stack[top].rc = -1;
                free(child);
                continue;
            }
            if (S_ISDIR(cst.st_mode)) {
                DIR *cd = opendir(child);
                char **ckids = NULL;
                size_t cnk = 0, ckcap = 0;
                struct rmframe nf;
                if (!cd) {
                    cu_error(0, errno, "cannot open directory '%s'", child);
                    stack[top].rc = -1;
                    free(child);
                    continue;
                }
                errno = 0;
                while ((de = readdir(cd)) != NULL) {
                    if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                        continue;
                    if (cnk == ckcap) {
                        ckcap = ckcap ? ckcap * 2 : 16;
                        ckids = cu_xrealloc(ckids, ckcap * sizeof *ckids);
                    }
                    ckids[cnk++] = join_path(child, de->d_name);
                }
                if (errno != 0) {
                    cu_error(0, errno, "reading directory '%s'", child);
                    status = 1;
                }
                closedir(cd);
                nf.path = child; /* takes ownership */
                nf.kids = ckids;
                nf.nk = cnk;
                nf.idx = 0;
                nf.rc = 0;
                if (nstack == cap) {
                    cap *= 2;
                    stack = cu_xrealloc(stack, cap * sizeof *stack);
                }
                stack[nstack++] = nf;
            } else {
                if (unlink(child) != 0) {
                    cu_error(0, errno, "cannot remove '%s'", child);
                    stack[top].rc = -1;
                }
                free(child);
            }
            continue;
        }
        {
            struct rmframe done = stack[top];
            int frc = done.rc;
            size_t k;
            nstack--;
            if (frc == 0) {
                if (rmdir(done.path) != 0) {
                    cu_error(0, errno, "cannot remove '%s'", done.path);
                    frc = -1;
                }
            }
            for (k = 0; k < done.nk; k++) free(done.kids[k]);
            free(done.kids);
            free(done.path);
            if (nstack == 0) {
                free(stack);
                return frc;
            }
            if (frc != 0) stack[nstack - 1].rc = -1;
        }
    }
    free(stack);
    return 0;
}

struct copyitem {
    char *src;
    char *dst;
    struct stat sst;
    int action; /* 1 = apply directory metadata after children */
};

static void copy_push(struct copyitem **sp, size_t *n, size_t *cap,
                      char *src, char *dst, const struct stat *sst, int action)
{
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *sp = cu_xrealloc(*sp, *cap * sizeof **sp);
    }
    (*sp)[*n].src = src;
    (*sp)[*n].dst = dst;
    if (sst) (*sp)[*n].sst = *sst;
    (*sp)[*n].action = action;
    (*n)++;
}

static int copy_file_data(const char *src, const char *dst, const struct stat *sst)
{
    int sfd = open(src, O_RDONLY), dfd, rc = 0;
    static char buf[65536];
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

/* Iterative depth-first copy of one tree, no recursion on depth. */
static int copy_tree(const char *root_src, const char *root_dst, const struct stat *root_sst)
{
    struct copyitem *stack = NULL;
    size_t nstack = 0, cap = 0;
    int rc = 0;

    copy_push(&stack, &nstack, &cap, cu_xstrdup(root_src), cu_xstrdup(root_dst),
              root_sst, 0);
    while (nstack > 0) {
        struct copyitem it = stack[--nstack];
        if (it.action) {
            if (chown(it.dst, it.sst.st_uid, it.sst.st_gid) != 0) { /* best effort */ }
            if (chmod(it.dst, it.sst.st_mode & 07777) != 0) { /* best effort */ }
            {
                struct timespec ts[2];
                ts[0] = CU_ST_ATIM(&it.sst); ts[1] = CU_ST_MTIM(&it.sst);
                if (utimensat(AT_FDCWD, it.dst, ts, 0) != 0) { /* best effort */ }
            }
            free(it.src);
            free(it.dst);
            continue;
        }
        {
            struct stat sst;
            if (lstat(it.src, &sst) != 0) {
                cu_error(0, errno, "stat '%s'", it.src);
                rc = -1;
                free(it.src);
                free(it.dst);
                continue;
            }
            if (S_ISLNK(sst.st_mode)) {
                size_t bcap = 256;
                char *t;
                for (;;) {
                    ssize_t n;
                    t = cu_xmalloc(bcap);
                    n = readlink(it.src, t, bcap);
                    if (n < 0) { free(t); cu_error(0, errno, "readlink '%s'", it.src); rc = -1; t = NULL; break; }
                    if ((size_t)n < bcap) { t[n] = '\0'; break; }
                    free(t); bcap *= 2;
                }
                if (t && symlink(t, it.dst) != 0) { cu_error(0, errno, "symlink '%s'", it.dst); rc = -1; }
                free(t);
            } else if (S_ISDIR(sst.st_mode)) {
                DIR *d;
                struct dirent *de;
                char **names = NULL;
                size_t nn = 0, ncap = 0, k;
                if (mkdir(it.dst, (sst.st_mode & 0777) | 0700) != 0) {
                    cu_error(0, errno, "mkdir '%s'", it.dst);
                    rc = -1;
                    free(it.src);
                    free(it.dst);
                    continue;
                }
                d = opendir(it.src);
                if (!d) {
                    cu_error(0, errno, "opendir '%s'", it.src);
                    free(it.src);
                    free(it.dst);
                    rc = -1;
                    continue;
                }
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
                    cu_error(0, errno, "reading directory '%s'", it.src);
                    rc = -1;
                }
                closedir(d);
                copy_push(&stack, &nstack, &cap, it.src, it.dst, &sst, 1);
                for (k = nn; k > 0; k--) {
                    char *s2 = join_path(it.src, names[k - 1]);
                    char *d2 = join_path(it.dst, names[k - 1]);
                    free(names[k - 1]);
                    copy_push(&stack, &nstack, &cap, s2, d2, NULL, 0);
                }
                free(names);
            } else if (S_ISFIFO(sst.st_mode)) {
                if (mkfifo(it.dst, sst.st_mode & 0777) != 0) {
                    cu_error(0, errno, "mkfifo '%s'", it.dst);
                    rc = -1;
                }
            } else if (S_ISREG(sst.st_mode)) {
                if (copy_file_data(it.src, it.dst, &sst) != 0) rc = -1;
            } else {
                cu_error(0, 0, "cannot move special file '%s'", it.src);
                rc = -1;
            }
        }
        free(it.src);
        free(it.dst);
    }
    free(stack);
    return rc;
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
        if (no_clobber) return 0;
        if (update_flag) {
            if (CU_ST_MTIM(&sst).tv_sec < CU_ST_MTIM(&dstst).tv_sec ||
                (CU_ST_MTIM(&sst).tv_sec == CU_ST_MTIM(&dstst).tv_sec &&
                 CU_ST_MTIM(&sst).tv_nsec <= CU_ST_MTIM(&dstst).tv_nsec))
                return 0;
        }
        if (backup_flag && !S_ISDIR(dstst.st_mode)) {
            char *bak = cu_xmalloc(strlen(dst) + strlen(suffix) + 1);
            strcpy(bak, dst);
            strcat(bak, suffix);
            if (rename(dst, bak) != 0) {
                cu_error(0, errno, "cannot backup '%s'", dst);
                free(bak);
                return -1;
            }
            free(bak);
            goto moved;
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
    if (rename(src, dst) == 0) goto moved;
    if (errno == EXDEV) {
        /* The destination may still exist (rename would have replaced it on
         * the same file system). Remove it before copying. */
        if (lstat(dst, &dstst) == 0) {
            if (S_ISDIR(dstst.st_mode)) {
                if (!S_ISDIR(sst.st_mode)) {
                    cu_error(0, EISDIR, "cannot overwrite directory '%s' with non-directory", dst);
                    return -1;
                }
                if (rmdir(dst) != 0) {
                    cu_error(0, errno, "cannot overwrite directory '%s'", dst);
                    return -1;
                }
            } else {
                if (unlink(dst) != 0) {
                    cu_error(0, errno, "cannot remove '%s'", dst);
                    return -1;
                }
            }
        }
        if (copy_tree(src, dst, &sst) != 0) return -1;
        if (remove_tree(src) != 0) return -1;
        goto moved;
    }
    cu_error(0, errno, "cannot move '%s' to '%s'", src, dst);
    return -1;
moved:
    if (verbose_flag) printf("renamed '%s' -> '%s'\n", src, dst);
    return 0;
}

int main(int argc, char **argv)
{
    int opt, i, nsrc, src_end;
    const char *target, *tdir = NULL;
    int target_is_dir;
    struct stat tst;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "finubTt:S:v")) != -1) {
        switch (opt) {
        case 'f': force_flag = 1; interactive_flag = 0; break;
        case 'i': interactive_flag = 1; force_flag = 0; break;
        case 'n': no_clobber = 1; break;
        case 'u': update_flag = 1; break;
        case 'b': backup_flag = 1; break;
        case 'S': suffix = optarg; break;
        case 'T': no_target_dir = 1; break;
        case 't': tdir = optarg; break;
        case 'v': verbose_flag = 1; break;
        default: return 2;
        }
    }
    (void)force_flag;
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
            cu_error(2, 0, "usage: mv [-fi] source_file target_file");
            return 2;
        }
        target = argv[argc - 1];
        target_is_dir = !no_target_dir && (stat(target, &tst) == 0 && S_ISDIR(tst.st_mode));
        if (nsrc > 1 && !target_is_dir) {
            cu_error(0, ENOTDIR, "target '%s' is not a directory", target);
            return 1;
        }
        src_end = argc - 1;
    }
    for (i = optind; i < src_end; i++) {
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
