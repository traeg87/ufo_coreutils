#include "cu.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <grp.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int recursive_flag, nofollow_flag, status;
static char follow_mode = 'P';

struct dinode { dev_t dev; ino_t ino; };
static struct dinode *seen_nodes;
static size_t n_seen, cap_seen;

/* Return 1 when this directory was not visited before. */
static int mark_visited(dev_t dev, ino_t ino)
{
    size_t k;
    for (k = 0; k < n_seen; k++)
        if (seen_nodes[k].dev == dev && seen_nodes[k].ino == ino) return 0;
    if (n_seen == cap_seen) {
        cap_seen = cap_seen ? cap_seen * 2 : 32;
        seen_nodes = cu_xrealloc(seen_nodes, cap_seen * sizeof *seen_nodes);
    }
    seen_nodes[n_seen].dev = dev;
    seen_nodes[n_seen].ino = ino;
    n_seen++;
    return 1;
}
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
        char *ep;
        unsigned long long v;
        errno = 0;
        v = strtoull(s, &ep, 10);
        if (errno || *ep != '\0' || v >= (unsigned long long)(gid_t)-1) {
            cu_error(0, 0, "invalid group: '%s'", s);
            return -1;
        }
        target_gid = (gid_t)v;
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
    if (!is_link && stat(path, &st) == 0 && S_ISREG(st.st_mode) && geteuid() != 0 &&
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
        int follow;
        if (!recursive_flag) follow = !nofollow_flag;
        else if (nofollow_flag) follow = 0;
        else follow = (follow_mode == 'L') || (top && follow_mode == 'H');
        if (!follow) {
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
        if (!mark_visited(st.st_dev, st.st_ino)) return;
        if (recursive_flag) {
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
        change_one(path, 0);
    } else {
        change_one(path, 0);
    }
}

int main(int argc, char **argv)
{
    int opt, i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "RhHLP")) != -1) {
        switch (opt) {
        case 'R': recursive_flag = 1; break;
        case 'h': nofollow_flag = 1; break;
        case 'H': follow_mode = 'H'; break;
        case 'L': follow_mode = 'L'; break;
        case 'P': follow_mode = 'P'; break;
        default: return 2;
        }
    }
    if (argc - optind < 2) {
        cu_error(2, 0, "usage: chgrp [-h] group file... | chgrp -R [-H|-L|-P] group file...");
        return 2;
    }
    if (parse_gid(argv[optind++]) != 0) return 1;
    for (i = optind; i < argc; i++) walk(argv[i], 1);
    free(seen_nodes);
    return status;
}
