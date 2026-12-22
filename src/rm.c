#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int force_flag, interactive_flag, recurse_flag, dir_flag, verbose_flag;
static int status;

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

static char *join_path(const char *dir, const char *name)
{
    size_t dl = strlen(dir), nl = strlen(name);
    char *p = cu_xmalloc(dl + nl + 2);
    memcpy(p, dir, dl);
    p[dl] = '/';
    memcpy(p + dl + 1, name, nl + 1);
    return p;
}

/* Remove a non-directory entry. Returns 0, 1 (declined), or -1. */
static int remove_nondir(const char *path)
{
    if (interactive_flag && !force_flag && !prompt_yes("remove file", path))
        return 1;
    if (unlink(path) != 0) {
        if (force_flag && errno == ENOENT) return 0;
        cu_error(0, errno, "cannot remove '%s'", path);
        return -1;
    }
    if (verbose_flag) printf("removed '%s'\n", path);
    return 0;
}

struct frame {
    char *path;
    char **names;
    size_t nnames;
    size_t idx;
    int rc; /* 0 ok, 1 declined, -1 error */
};

static void merge_rc(int *dst, int r)
{
    if (r < 0) *dst = -1;
    else if (r > 0 && *dst == 0) *dst = 1;
}

/* Open a directory and collect its child names. Returns 0 on success, -1 on
 * error, or 1 when the interactive descend prompt was declined. */
static int open_frame(struct frame *f, const char *path)
{
    DIR *d;
    struct dirent *de;
    char **names = NULL;
    size_t nnames = 0, capnames = 0, k;

    f->path = cu_xstrdup(path);
    f->names = NULL;
    f->nnames = 0;
    f->idx = 0;
    f->rc = 0;
    d = opendir(path);
    if (!d) {
        cu_error(0, errno, "cannot open directory '%s'", path);
        free(f->path);
        f->path = NULL;
        return -1;
    }
    while ((de = readdir(d)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;
        if (nnames == capnames) {
            capnames = capnames ? capnames * 2 : 16;
            names = cu_xrealloc(names, capnames * sizeof *names);
        }
        names[nnames++] = cu_xstrdup(de->d_name);
    }
    closedir(d);
    if (nnames > 0 && interactive_flag && !force_flag &&
        !prompt_yes("descend into directory", path)) {
        for (k = 0; k < nnames; k++) free(names[k]);
        free(names);
        free(f->path);
        f->path = NULL;
        return 1;
    }
    f->names = names;
    f->nnames = nnames;
    return 0;
}

static void free_frame(struct frame *f)
{
    size_t k;
    if (f->names) {
        for (k = 0; k < f->nnames; k++) free(f->names[k]);
        free(f->names);
    }
    free(f->path);
}

/* Iterative depth-first removal with an explicit directory stack. */
static int remove_tree(const char *root)
{
    struct frame *stack = NULL;
    size_t nstack = 0, cap = 0;
    struct frame first;
    int r;

    r = open_frame(&first, root);
    if (r != 0) return r < 0 ? -1 : 1;
    cap = 8;
    stack = cu_xmalloc(cap * sizeof *stack);
    stack[nstack++] = first;

    while (nstack > 0) {
        size_t top = nstack - 1;
        struct frame *f = &stack[top];

        if (f->idx < f->nnames) {
            char *name = f->names[f->idx];
            char *child = join_path(f->path, name);
            struct stat st;
            int crc;
            int pushed = 0;

            f->names[f->idx] = NULL;
            f->idx++;
            free(name);
            if (lstat(child, &st) != 0) {
                if (force_flag && errno == ENOENT) crc = 0;
                else {
                    cu_error(0, errno, "cannot remove '%s'", child);
                    crc = -1;
                }
            } else if (S_ISDIR(st.st_mode)) {
                struct frame nf;
                if (!recurse_flag) {
                    cu_error(0, EISDIR, "cannot remove '%s'", child);
                    crc = -1;
                } else {
                    crc = open_frame(&nf, child);
                    if (crc < 0) crc = -1;
                    else if (crc > 0) crc = 1;
                    else {
                        if (nstack == cap) {
                            cap *= 2;
                            stack = cu_xrealloc(stack, cap * sizeof *stack);
                        }
                        stack[nstack++] = nf;
                        pushed = 1;
                    }
                }
            } else {
                crc = remove_nondir(child);
            }
            free(child);
            if (!pushed) merge_rc(&stack[top].rc, crc);
            continue;
        }

        {
            struct frame done = stack[top];
            int frc = done.rc;
            nstack--;
            if (frc == 0) {
                if (interactive_flag && !prompt_yes("remove directory", done.path))
                    frc = 1;
                else if (rmdir(done.path) != 0) {
                    cu_error(0, errno, "cannot remove '%s'", done.path);
                    frc = -1;
                } else if (verbose_flag) {
                    printf("removed directory '%s'\n", done.path);
                }
            }
            free_frame(&done);
            if (nstack == 0) {
                free(stack);
                return frc;
            }
            merge_rc(&stack[nstack - 1].rc, frc);
        }
    }
    free(stack);
    return 0;
}

static int remove_entry(const char *path)
{
    struct stat st;

    if (lstat(path, &st) != 0) {
        if (force_flag && errno == ENOENT) return 0;
        cu_error(0, errno, "cannot remove '%s'", path);
        return -1;
    }
    if (S_ISDIR(st.st_mode)) {
        if (dir_flag && !recurse_flag) {
            if (rmdir(path) != 0) {
                cu_error(0, errno, "cannot remove '%s'", path);
                return -1;
            }
            if (verbose_flag) printf("removed directory '%s'\n", path);
            return 0;
        }
        if (!recurse_flag) {
            cu_error(0, EISDIR, "cannot remove '%s'", path);
            return -1;
        }
        return remove_tree(path);
    }
    return remove_nondir(path);
}

static int refuse_name(const char *path)
{
    size_t len = strlen(path), end = len, start;
    size_t clen;
    while (end > 1 && path[end - 1] == '/') end--;
    if (end == 0) return 0;
    if (end == 1 && path[0] == '/') return 1;
    start = end;
    while (start > 0 && path[start - 1] != '/') start--;
    clen = end - start;
    if (clen == 1 && path[start] == '.') return 1;
    if (clen == 2 && path[start] == '.' && path[start + 1] == '.') return 1;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "dfiRrv")) != -1) {
        switch (opt) {
        case 'd': dir_flag = 1; break;
        case 'f': force_flag = 1; interactive_flag = 0; break;
        case 'i': interactive_flag = 1; force_flag = 0; break;
        case 'r':
        case 'R': recurse_flag = 1; break;
        case 'v': verbose_flag = 1; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        if (force_flag) return 0;
        cu_error(2, 0, "usage: rm [-fiRr] file...");
        return 2;
    }
    for (i = optind; i < argc; i++) {
        if (refuse_name(argv[i])) {
            cu_error(0, 0, "refusing to remove '%s'", argv[i]);
            status = 1;
            continue;
        }
        if (remove_entry(argv[i]) < 0) status = 1;
    }
    return status;
}
