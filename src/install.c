#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int status;
static mode_t umask_val;
static int backup_flag;
static const char *suffix = "~";

static int backup_existing(const char *dst)
{
    struct stat st;
    char *bak;
    if (!backup_flag || lstat(dst, &st) != 0) return 0;
    bak = cu_xmalloc(strlen(dst) + strlen(suffix) + 1);
    strcpy(bak, dst);
    strcat(bak, suffix);
    if (rename(dst, bak) != 0) {
        cu_error(0, errno, "cannot backup '%s'", dst);
        free(bak);
        return -1;
    }
    free(bak);
    return 0;
}

static char *join(const char *dir, const char *name)
{
    size_t dl = strlen(dir), nl = strlen(name);
    int slash = !(dl > 0 && dir[dl - 1] == '/');
    char *p = cu_xmalloc(dl + nl + 2);
    memcpy(p, dir, dl);
    if (slash) p[dl++] = '/';
    memcpy(p + dl, name, nl + 1);
    return p;
}

static const char *base_name(const char *p)
{
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

static int mkdir_p(const char *path, mode_t mode)
{
    char *tmp = cu_xstrdup(path);
    size_t len = strlen(tmp);
    char *p;
    if (len > 1 && tmp[len - 1] == '/') tmp[--len] = '\0';
    for (p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) {
                cu_error(0, errno, "cannot create directory '%s'", tmp);
                free(tmp);
                return -1;
            }
            *p = '/';
        }
    }
    if (mkdir(tmp, mode) != 0) {
        struct stat st;
        if (errno != EEXIST || stat(tmp, &st) != 0 || !S_ISDIR(st.st_mode)) {
            cu_error(0, errno, "cannot create directory '%s'", tmp);
            free(tmp);
            return -1;
        }
    } else if (chmod(tmp, mode) != 0) {
        cu_error(0, errno, "cannot change permissions of '%s'", tmp);
        free(tmp);
        return -1;
    }
    free(tmp);
    return 0;
}

static int copy_file(const char *src, const char *dst, mode_t mode, int have_mode,
                     uid_t uid, gid_t gid, int have_owner, int preserve, int dolink)
{
    static char buf[65536];
    struct stat sst, dstst;
    int sfd, dfd, existed = 0;

    if (lstat(src, &sst) != 0) {
        cu_error(0, errno, "cannot stat '%s'", src);
        return -1;
    }
    if (lstat(dst, &dstst) == 0) {
        existed = 1;
        if (S_ISDIR(dstst.st_mode)) {
            cu_error(0, EISDIR, "cannot overwrite directory '%s' with non-directory", dst);
            return -1;
        }
    }
    if (S_ISLNK(sst.st_mode)) {
        char *target;
        size_t cap = 256;
        ssize_t n;
        for (;;) {
            target = cu_xmalloc(cap);
            n = readlink(src, target, cap);
            if (n < 0) { cu_error(0, errno, "cannot readlink '%s'", src); free(target); return -1; }
            if ((size_t)n < cap) { target[n] = '\0'; break; }
            free(target);
            cap *= 2;
        }
        unlink(dst);
        if (symlink(target, dst) != 0) {
            cu_error(0, errno, "cannot create symbolic link '%s'", dst);
            free(target);
            return -1;
        }
        free(target);
        return 0;
    }
    if (S_ISDIR(sst.st_mode)) {
        cu_error(0, EISDIR, "omitting directory '%s'", src);
        return -1;
    }
    sfd = open(src, O_RDONLY);
    if (sfd < 0) { cu_error(0, errno, "cannot open '%s'", src); return -1; }
    unlink(dst);
    dfd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, have_mode ? (mode | 0200) : 0666);
    if (dfd < 0) { cu_error(0, errno, "cannot create '%s'", dst); close(sfd); return -1; }
    for (;;) {
        ssize_t n = read(sfd, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "%s: read error", src);
            close(sfd); close(dfd); unlink(dst);
            return -1;
        }
        if (n == 0) break;
        if (cu_write_all(dfd, buf, (size_t)n) != n) {
            cu_error(0, errno, "%s", dst);
            close(sfd); close(dfd); unlink(dst);
            return -1;
        }
    }
    if (close(sfd) != 0) { cu_error(0, errno, "read error on '%s'", src); close(dfd); return -1; }
    if (dolink) {
        pid_t pid = fork();
        if (pid == 0) {
            execlp("strip", "strip", "--", dst, (char *)NULL);
            _exit(127);
        } else if (pid < 0) {
            cu_error(0, errno, "fork");
            close(dfd);
            return -1;
        } else {
            int st;
            while (waitpid(pid, &st, 0) < 0 && errno == EINTR) { }
            if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
                cu_error(0, 0, "strip failed for '%s'", dst);
                close(dfd);
                return -1;
            }
        }
    }
    if (have_owner) {
        if (fchown(dfd, uid, gid) != 0) {
            cu_error(0, errno, "cannot change ownership of '%s'", dst);
            close(dfd);
            return -1;
        }
    }
    if (have_mode) {
        if (fchmod(dfd, mode) != 0) {
            cu_error(0, errno, "cannot change permissions of '%s'", dst);
            close(dfd);
            return -1;
        }
    } else if (!existed) {
        if (fchmod(dfd, (sst.st_mode & 0777) & ~umask_val) != 0) {
            cu_error(0, errno, "cannot change permissions of '%s'", dst);
            close(dfd);
            return -1;
        }
    }
    if (preserve) {
        struct timespec ts[2];
        ts[0] = CU_ST_ATIM(&sst);
        ts[1] = CU_ST_MTIM(&sst);
        futimens(dfd, ts);
    }
    if (close(dfd) != 0) {
        cu_error(0, errno, "%s", dst);
        return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, dmode = 0, dmkdirs = 0, preserve = 0, dolink = 0, compare = 0, target_file = 0;
    int have_mode = 0, have_owner = 0;
    mode_t mode = 0755;
    uid_t uid = 0;
    gid_t gid = 0;
    const char *tdir = NULL;
    int i;

    cu_init(argv[0]);
    umask_val = umask(0);
    umask(umask_val);
    while ((opt = getopt(argc, argv, "dDm:o:g:spt:TvCbS:")) != -1) {
        switch (opt) {
        case 'd': dmode = 1; break;
        case 'D': dmkdirs = 1; break;
        case 'b': backup_flag = 1; break;
        case 'S': suffix = optarg; break;
        case 'm':
            if (cu_parse_mode(optarg, 0, umask_val, &mode) != 0) {
                cu_error(2, 0, "invalid mode '%s'", optarg);
                return 2;
            }
            have_mode = 1;
            break;
        case 'o': {
            struct passwd *pw = getpwnam(optarg);
            char *end;
            if (pw) uid = pw->pw_uid;
            else {
                unsigned long v = strtoul(optarg, &end, 10);
                if (!*optarg || *end) { cu_error(2, 0, "invalid user '%s'", optarg); return 2; }
                uid = (uid_t)v;
            }
            have_owner = 1;
            break;
        }
        case 'g': {
            struct group *gr = getgrnam(optarg);
            char *end;
            if (gr) gid = gr->gr_gid;
            else {
                unsigned long v = strtoul(optarg, &end, 10);
                if (!*optarg || *end) { cu_error(2, 0, "invalid group '%s'", optarg); return 2; }
                gid = (gid_t)v;
            }
            have_owner = 1;
            break;
        }
        case 's': dolink = 1; break;
        case 'p': preserve = 1; break;
        case 't': tdir = optarg; break;
        case 'T': target_file = 1; break;
        case 'C': compare = 1; break;
        case 'v': break;
        default: return 2;
        }
    }
    (void)compare;
    if (dmode) {
        if (optind == argc) { cu_error(2, 0, "missing operand"); return 2; }
        if (!have_mode) mode = 0755;
        for (i = optind; i < argc; i++) {
            if (mkdir_p(argv[i], mode & 07777) != 0) status = 1;
            else if (have_owner && chown(argv[i], uid, gid) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
        }
        return status;
    }
    if (tdir) {
        for (i = optind; i < argc; i++) {
            char *dst = join(tdir, base_name(argv[i]));
            if (dmkdirs) mkdir_p(tdir, 0755);
            if (backup_existing(dst) != 0 ||
                copy_file(argv[i], dst, mode, have_mode, uid, gid, have_owner, preserve, dolink) != 0) status = 1;
            free(dst);
        }
        return status;
    }
    if (argc - optind < 2) {
        cu_error(2, 0, "usage: install [option]... source dest");
        return 2;
    }
    {
        struct stat st;
        int dest_dir = !target_file && (stat(argv[argc - 1], &st) == 0 && S_ISDIR(st.st_mode));
        for (i = optind; i < argc - 1; i++) {
            char *dst;
            if (dest_dir) dst = join(argv[argc - 1], base_name(argv[i]));
            else dst = cu_xstrdup(argv[argc - 1]);
            if (dmkdirs) {
                char *slash = strrchr(dst, '/');
                if (slash && slash != dst) {
                    char *dir = cu_xstrndup(dst, (size_t)(slash - dst));
                    mkdir_p(dir, 0755);
                    free(dir);
                }
            }
            if (backup_existing(dst) != 0 ||
                copy_file(argv[i], dst, mode, have_mode, uid, gid, have_owner, preserve, dolink) != 0) status = 1;
            free(dst);
        }
    }
    return status;
}
