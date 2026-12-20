#include "cu.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int recursive_flag, nofollow_flag, status;
static uid_t target_uid;
static gid_t target_gid;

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

static int all_digits(const char *s)
{
    if (!*s) return 0;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

static int parse_ids(const char *spec)
{
    const char *colon = strchr(spec, ':');
    char *left = colon ? cu_xstrndup(spec, (size_t)(colon - spec)) : cu_xstrdup(spec);
    const char *right = colon ? colon + 1 : NULL;
    struct passwd *pw = NULL;
    struct group *gr;
    int rc = 0;

    target_uid = (uid_t)-1;
    target_gid = (gid_t)-1;
    if (*left) {
        if (all_digits(left)) {
            target_uid = (uid_t)strtoul(left, NULL, 10);
            pw = getpwuid(target_uid);
        } else {
            pw = getpwnam(left);
            if (!pw) {
                cu_error(0, 0, "invalid user: '%s'", left);
                rc = -1;
            } else {
                target_uid = pw->pw_uid;
            }
        }
    } else if (!colon) {
        cu_error(0, 0, "missing user/group");
        rc = -1;
    }
    if (rc == 0 && colon) {
        if (*right) {
            if (all_digits(right)) {
                target_gid = (gid_t)strtoul(right, NULL, 10);
            } else {
                gr = getgrnam(right);
                if (!gr) {
                    cu_error(0, 0, "invalid group: '%s'", right);
                    rc = -1;
                } else {
                    target_gid = gr->gr_gid;
                }
            }
        } else if (target_uid != (uid_t)-1) {
            /* "user:" means the user's login group. */
            if (!pw) pw = getpwuid(target_uid);
            if (pw) target_gid = pw->pw_gid;
        }
    }
    free(left);
    return rc;
}

static void change_one(const char *path, int is_link)
{
    struct stat st;
    int r;

    if (is_link) r = lchown(path, target_uid, target_gid);
    else r = chown(path, target_uid, target_gid);
    if (r != 0) {
        cu_error(0, errno, "changing ownership of '%s'", path);
        status = 1;
        return;
    }
    if (stat(path, &st) == 0 && S_ISREG(st.st_mode) && geteuid() != 0 &&
        (st.st_mode & (S_ISUID | S_ISGID))) {
        /* POSIX: clear set-user-ID and set-group-ID bits for unprivileged callers. */
        chmod(path, st.st_mode & ~(mode_t)(S_ISUID | S_ISGID));
    }
}

static void walk(const char *path, int top)
{
    struct stat st;
    if (lstat(path, &st) != 0) {
        cu_error(0, errno, "cannot access '%s'", path);
        status = 1;
        return;
    }
    if (S_ISLNK(st.st_mode)) {
        if (!top) return;
        if (nofollow_flag) {
            change_one(path, 1);
            return;
        }
        if (stat(path, &st) != 0) {
            cu_error(0, errno, "cannot access '%s'", path);
            status = 1;
            return;
        }
    }
    if (S_ISDIR(st.st_mode)) {
        if (recursive_flag) {
            DIR *d = opendir(path);
            struct dirent *de;
            if (d) {
                while ((de = readdir(d)) != NULL) {
                    char *child;
                    if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                        continue;
                    child = join_path(path, de->d_name);
                    walk(child, 0);
                    free(child);
                }
                closedir(d);
            }
        }
        change_one(path, 0);
    } else {
        change_one(path, 0);
    }
}

int main(int argc, char **argv)
{
    int opt, i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "Rh")) != -1) {
        switch (opt) {
        case 'R': recursive_flag = 1; break;
        case 'h': nofollow_flag = 1; break;
        default: return 2;
        }
    }
    if (argc - optind < 2) {
        cu_error(2, 0, "usage: chown [-Rh] owner[:group] file...");
        return 2;
    }
    if (parse_ids(argv[optind++]) != 0) return 1;
    for (i = optind; i < argc; i++) walk(argv[i], 1);
    return status;
}
