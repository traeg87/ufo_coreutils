#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int force_flag, interactive_flag, recurse_flag;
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

static int remove_entry(const char *path)
{
    struct stat st;

    if (lstat(path, &st) != 0) {
        if (force_flag && errno == ENOENT) return 0;
        cu_error(0, errno, "cannot remove '%s'", path);
        return -1;
    }
    if (S_ISDIR(st.st_mode)) {
        DIR *d;
        struct dirent *de;
        int rc = 0;

        if (!recurse_flag) {
            cu_error(0, EISDIR, "cannot remove '%s'", path);
            return -1;
        }
        d = opendir(path);
        if (!d) {
            cu_error(0, errno, "cannot open directory '%s'", path);
            return -1;
        }
        {
            char **names = NULL;
            size_t nnames = 0, capnames = 0, k;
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
                return 1;
            }
            for (k = 0; k < nnames; k++) {
                char *child = join_path(path, names[k]);
                int r = remove_entry(child);
                if (r < 0) rc = -1;
                else if (r > 0 && rc == 0) rc = 1;
                free(child);
                free(names[k]);
            }
            free(names);
        }
        if (rc != 0) return rc;
        if (interactive_flag && !prompt_yes("remove directory", path)) return 1;
        if (rmdir(path) != 0) {
            cu_error(0, errno, "cannot remove '%s'", path);
            return -1;
        }
        return 0;
    }
    if (interactive_flag && !force_flag && !prompt_yes("remove file", path))
        return 1;
    if (unlink(path) != 0) {
        if (force_flag && errno == ENOENT) return 0;
        cu_error(0, errno, "cannot remove '%s'", path);
        return -1;
    }
    return 0;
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
    while ((opt = getopt(argc, argv, "fiRr")) != -1) {
        switch (opt) {
        case 'f': force_flag = 1; interactive_flag = 0; break;
        case 'i': interactive_flag = 1; force_flag = 0; break;
        case 'r':
        case 'R': recurse_flag = 1; break;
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
