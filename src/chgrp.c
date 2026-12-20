#include "cu.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <grp.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int recursive_flag, nofollow_flag, status;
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

static int parse_gid(const char *s)
{
    int digits = 1;
    const char *p;
    struct group *gr;
    if (!*s) return -1;
    for (p = s; *p; p++)
        if (!isdigit((unsigned char)*p)) { digits = 0; break; }
    if (digits) {
        target_gid = (gid_t)strtoul(s, NULL, 10);
        return 0;
    }
    gr = getgrnam(s);
    if (!gr) {
        cu_error(0, 0, "invalid group: '%s'", s);
        return -1;
    }
    target_gid = gr->gr_gid;
    return 0;
}

static void change_one(const char *path, int is_link)
{
    struct stat st;
    int r = is_link ? lchown(path, (uid_t)-1, target_gid)
                    : chown(path, (uid_t)-1, target_gid);
    if (r != 0) {
        cu_error(0, errno, "changing group of '%s'", path);
        status = 1;
        return;
    }
    if (stat(path, &st) == 0 && S_ISREG(st.st_mode) && geteuid() != 0 &&
        (st.st_mode & (S_ISUID | S_ISGID)))
        chmod(path, st.st_mode & ~(mode_t)(S_ISUID | S_ISGID));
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
        if (nofollow_flag) { change_one(path, 1); return; }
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
        cu_error(2, 0, "usage: chgrp [-Rh] group file...");
        return 2;
    }
    if (parse_gid(argv[optind++]) != 0) return 1;
    for (i = optind; i < argc; i++) walk(argv[i], 1);
    return status;
}
