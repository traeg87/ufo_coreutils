#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int aflag, sflag, kflag, xflag, follow_mode, status;

struct ident {
    dev_t dev;
    ino_t ino;
};

static struct ident *seen_dirs, *seen_files;
static size_t n_seen_dirs, cap_seen_dirs, n_seen_files, cap_seen_files;

static int seen_add(struct ident **arr, size_t *n, size_t *cap, dev_t dev, ino_t ino)
{
    size_t i;
    for (i = 0; i < *n; i++)
        if ((*arr)[i].dev == dev && (*arr)[i].ino == ino) return 1;
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 64;
        *arr = cu_xrealloc(*arr, *cap * sizeof **arr);
    }
    (*arr)[*n].dev = dev;
    (*arr)[*n].ino = ino;
    (*n)++;
    return 0;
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

static void print_size(unsigned long long blocks512, const char *path)
{
    unsigned long long v;
    if (kflag) v = (blocks512 + 1) / 2;
    else v = blocks512;
    printf("%llu\t%s\n", v, path);
}

/* Returns total 512-byte blocks; *ok set to 0 if the entry was skipped. */
static unsigned long long du_path(const char *path, int top, dev_t rootdev, int *ok)
{
    struct stat st;
    int r;
    int follow = (follow_mode == 2) || (follow_mode == 1 && top);

    r = follow ? stat(path, &st) : lstat(path, &st);
    if (r != 0) {
        cu_error(0, errno, "%s", path);
        status = 1;
        *ok = 0;
        return 0;
    }
    if (top) rootdev = st.st_dev;
    if (!top && xflag && st.st_dev != rootdev) {
        *ok = 0;
        return 0;
    }
    if (S_ISDIR(st.st_mode)) {
        unsigned long long total = (unsigned long long)st.st_blocks;
        DIR *d;
        struct dirent *de;
        if (seen_add(&seen_dirs, &n_seen_dirs, &cap_seen_dirs, st.st_dev, st.st_ino)) {
            *ok = 0;
            return 0;
        }
        d = opendir(path);
        if (!d) {
            cu_error(0, errno, "%s", path);
            status = 1;
        } else {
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
                cu_error(0, errno, "%s", path);
                status = 1;
            }
            closedir(d);
            for (k = 0; k < nnames; k++) {
                char *child = join_path(path, names[k]);
                int cok = 1;
                total += du_path(child, 0, rootdev, &cok);
                free(child);
                free(names[k]);
            }
            free(names);
        }
        if (sflag) {
            if (top) print_size(total, path);
        } else {
            print_size(total, path);
        }
        *ok = 1;
        return total;
    }
    if (st.st_nlink > 1 &&
        seen_add(&seen_files, &n_seen_files, &cap_seen_files, st.st_dev, st.st_ino)) {
        *ok = 0;
        return 0;
    }
    if ((sflag && top) || (!sflag && (aflag || top)))
        print_size((unsigned long long)st.st_blocks, path);
    *ok = 1;
    return (unsigned long long)st.st_blocks;
}

int main(int argc, char **argv)
{
    int opt, i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "asHkLx")) != -1) {
        switch (opt) {
        case 'a': aflag = 1; break;
        case 's': sflag = 1; break;
        case 'H': follow_mode = 1; break;
        case 'k': kflag = 1; break;
        case 'L': follow_mode = 2; break;
        case 'x': xflag = 1; break;
        default: return 2;
        }
    }
    if (aflag && sflag) {
        cu_error(2, 0, "-a and -s are mutually exclusive");
        return 2;
    }
    if (optind == argc) {
        int ok;
        du_path(".", 1, 0, &ok);
    } else {
        for (i = optind; i < argc; i++) {
            int ok;
            du_path(argv[i], 1, 0, &ok);
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
