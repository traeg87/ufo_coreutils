#include "cu.h"

#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct glist { gid_t *v; size_t n, cap; };

static void add_gid(struct glist *l, gid_t g)
{
    size_t i;
    for (i = 0; i < l->n; i++) if (l->v[i] == g) return;
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 16;
        l->v = cu_xrealloc(l->v, l->cap * sizeof *l->v);
    }
    l->v[l->n++] = g;
}

static int in_members(char *const *m, const char *name)
{
    for (; m && *m; m++) if (strcmp(*m, name) == 0) return 1;
    return 0;
}

static void show_list(const struct glist *l)
{
    size_t i;
    for (i = 0; i < l->n; i++) {
        struct group *gr = getgrgid(l->v[i]);
        if (i) putchar(' ');
        if (gr && gr->gr_name) fputs(gr->gr_name, stdout);
        else printf("%lu", (unsigned long)l->v[i]);
    }
    putchar('\n');
}

int main(int argc, char **argv)
{
    int opt, i, status = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "")) != -1) return 2;
    if (optind == argc) {
        struct glist l = { NULL, 0, 0 };
        int n = getgroups(0, NULL);
        add_gid(&l, getegid());
        add_gid(&l, getgid());
        if (n > 0) {
            gid_t *arr = cu_xmalloc((size_t)n * sizeof *arr);
            int m = getgroups(n, arr), j;
            for (j = 0; j < m; j++) add_gid(&l, arr[j]);
            free(arr);
        }
        show_list(&l);
        free(l.v);
    } else {
        for (i = optind; i < argc; i++) {
            struct passwd *pw = getpwnam(argv[i]);
            struct glist l = { NULL, 0, 0 };
            struct group *gr;
            if (!pw) {
                cu_error(0, 0, "'%s': no such user", argv[i]);
                status = 1;
                continue;
            }
            add_gid(&l, pw->pw_gid);
            setgrent();
            while ((gr = getgrent()) != NULL) {
                if (gr->gr_gid == pw->pw_gid || in_members(gr->gr_mem, pw->pw_name))
                    add_gid(&l, gr->gr_gid);
            }
            endgrent();
            show_list(&l);
            free(l.v);
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
