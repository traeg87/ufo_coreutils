#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int recursive_flag, status;
static const char *mode_spec;
static mode_t umask_val;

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

static int apply_one(const char *path)
{
    struct stat st;
    mode_t newmode;
    if (stat(path, &st) != 0) {
        cu_error(0, errno, "cannot access '%s'", path);
        return -1;
    }
    if (cu_parse_mode(mode_spec, st.st_mode, umask_val, &newmode) != 0) {
        cu_error(0, 0, "invalid mode '%s'", mode_spec);
        return -1;
    }
    if (chmod(path, newmode) != 0) {
        cu_error(0, errno, "changing permissions of '%s'", path);
        return -1;
    }
    return 0;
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
        if (top && apply_one(path) != 0) status = 1;
        return;
    }
    if (S_ISDIR(st.st_mode) && recursive_flag) {
        DIR *d = opendir(path);
        char **kids = NULL;
        size_t nk = 0, kcap = 0, k;
        if (!d) {
            cu_error(0, errno, "cannot open directory '%s'", path);
            status = 1;
        } else {
            struct dirent *de;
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
                status = 1;
            }
            closedir(d);
        }
        for (k = 0; k < nk; k++) {
            walk(kids[k], 0);
            free(kids[k]);
        }
        free(kids);
    }
    if (apply_one(path) != 0) status = 1;
}

int main(int argc, char **argv)
{
    int opt, i;
    mode_t dummy;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "R")) != -1) {
        switch (opt) {
        case 'R': recursive_flag = 1; break;
        default: return 2;
        }
    }
    if (argc - optind < 2) {
        cu_error(2, 0, "usage: chmod [-R] mode file...");
        return 2;
    }
    umask_val = umask(0);
    umask(umask_val);
    mode_spec = argv[optind++];
    if (cu_parse_mode(mode_spec, 0, umask_val, &dummy) != 0) {
        cu_error(2, 0, "invalid mode '%s'", mode_spec);
        return 2;
    }
    for (i = optind; i < argc; i++) {
        if (recursive_flag) walk(argv[i], 1);
        else if (apply_one(argv[i]) != 0) status = 1;
    }
    return status;
}
