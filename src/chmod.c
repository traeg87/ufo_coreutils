#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int recursive_flag, status, changes_flag, quiet_flag, verbose_flag, no_deref_flag;
static const char *mode_spec;
static mode_t umask_val;
static int have_ref;
static mode_t ref_mode;

static void mode_string(mode_t m, char out[10])
{
    out[0] = (m & S_IRUSR) ? 'r' : '-';
    out[1] = (m & S_IWUSR) ? 'w' : '-';
    out[2] = (m & S_IXUSR) ? 'x' : '-';
    out[3] = (m & S_IRGRP) ? 'r' : '-';
    out[4] = (m & S_IWGRP) ? 'w' : '-';
    out[5] = (m & S_IXGRP) ? 'x' : '-';
    out[6] = (m & S_IROTH) ? 'r' : '-';
    out[7] = (m & S_IWOTH) ? 'w' : '-';
    out[8] = (m & S_IXOTH) ? 'x' : '-';
    out[9] = '\0';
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

static int apply_one(const char *path)
{
    struct stat st;
    mode_t newmode;
    int r = no_deref_flag ? lstat(path, &st) : stat(path, &st);
    if (r != 0) {
        if (!quiet_flag) cu_error(0, errno, "cannot access '%s'", path);
        return -1;
    }
    if (have_ref) {
        newmode = ref_mode;
    } else if (cu_parse_mode(mode_spec, st.st_mode, umask_val, &newmode) != 0) {
        cu_error(0, 0, "invalid mode '%s'", mode_spec);
        return -1;
    }
    {
        int changed = ((st.st_mode & 07777) != (newmode & 07777));
        if (no_deref_flag) {
            if (fchmodat(AT_FDCWD, path, newmode, AT_SYMLINK_NOFOLLOW) != 0) {
                if (!quiet_flag) cu_error(0, errno, "changing permissions of '%s'", path);
                return -1;
            }
        } else if (chmod(path, newmode) != 0) {
            if (!quiet_flag) cu_error(0, errno, "changing permissions of '%s'", path);
            return -1;
        }
        if (verbose_flag || (changes_flag && changed)) {
            char old_s[10], new_s[10];
            mode_string(st.st_mode, old_s);
            mode_string(newmode, new_s);
            printf(changed ? "mode of '%s' changed from %04o (%s) to %04o (%s)\n"
                           : "mode of '%s' retained as %04o (%s)\n",
                   path, (unsigned)(st.st_mode & 07777), old_s,
                   (unsigned)(newmode & 07777), new_s);
        }
    }
    return 0;
}

struct item {
    char *path;
    int action; /* 1 = apply mode to directory after its children */
    int top;
};

static void push_item(struct item **sp, size_t *n, size_t *cap,
                      char *path, int action, int top)
{
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *sp = cu_xrealloc(*sp, *cap * sizeof **sp);
    }
    (*sp)[*n].path = path;
    (*sp)[*n].action = action;
    (*sp)[*n].top = top;
    (*n)++;
}

/* Iterative depth-first walk: children are visited before their directory,
 * in readdir order, with no recursion on directory depth. */
static void walk(const char *root)
{
    struct item *stack = NULL;
    size_t nstack = 0, cap = 0;

    push_item(&stack, &nstack, &cap, cu_xstrdup(root), 0, 1);
    while (nstack > 0) {
        struct item it = stack[--nstack];
        struct stat st;
        char *path = it.path;

        if (it.action) {
            if (apply_one(path) != 0) status = 1;
            free(path);
            continue;
        }
        if (lstat(path, &st) != 0) {
            cu_error(0, errno, "cannot access '%s'", path);
            status = 1;
            free(path);
            continue;
        }
        if (S_ISLNK(st.st_mode)) {
            if (it.top && apply_one(path) != 0) status = 1;
            free(path);
            continue;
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
            push_item(&stack, &nstack, &cap, path, 1, 0);
            for (k = nk; k > 0; k--)
                push_item(&stack, &nstack, &cap, kids[k - 1], 0, 0);
            free(kids);
        } else {
            if (apply_one(path) != 0) status = 1;
            free(path);
        }
    }
    free(stack);
}

int main(int argc, char **argv)
{
    int opt, i;
    mode_t dummy;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "Rcfvhr:")) != -1) {
        switch (opt) {
        case 'R': recursive_flag = 1; break;
        case 'c': changes_flag = 1; break;
        case 'f': quiet_flag = 1; break;
        case 'v': verbose_flag = 1; break;
        case 'h': no_deref_flag = 1; break;
        case 'r': {
            struct stat rst;
            if (stat(optarg, &rst) != 0) {
                if (!quiet_flag) cu_error(0, errno, "failed to get attributes of '%s'", optarg);
                return 1;
            }
            ref_mode = rst.st_mode & 07777;
            have_ref = 1;
            break;
        }
        default: return 2;
        }
    }
    if (argc - optind < (have_ref ? 1 : 2)) {
        cu_error(2, 0, "usage: chmod [-R] mode file...");
        return 2;
    }
    umask_val = umask(0);
    umask(umask_val);
    if (!have_ref) {
        mode_spec = argv[optind++];
        if (cu_parse_mode(mode_spec, 0, umask_val, &dummy) != 0) {
            cu_error(2, 0, "invalid mode '%s'", mode_spec);
            return 2;
        }
    }
    for (i = optind; i < argc; i++) {
        if (recursive_flag) walk(argv[i]);
        else if (apply_one(argv[i]) != 0) status = 1;
    }
    return status;
}
