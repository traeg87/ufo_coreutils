#include "cu.h"

#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct gid_list {
    gid_t *v;
    size_t n, cap;
};

static void add_gid(struct gid_list *l, gid_t g)
{
    size_t i;
    for (i = 0; i < l->n; i++)
        if (l->v[i] == g) return;
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 16;
        l->v = cu_xrealloc(l->v, l->cap * sizeof *l->v);
    }
    l->v[l->n++] = g;
}

static int in_group_list(char *const *members, const char *name)
{
    for (; members && *members; members++)
        if (strcmp(*members, name) == 0) return 1;
    return 0;
}

static int finish(void)
{
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        return 1;
    }
    return 0;
}

static void print_name_or_num(int is_user, unsigned long id)
{
    if (is_user) {
        struct passwd *pw = getpwuid((uid_t)id);
        if (pw) printf("%s", pw->pw_name);
        else printf("%lu", id);
    } else {
        struct group *gr = getgrgid((gid_t)id);
        if (gr) printf("%s", gr->gr_name);
        else printf("%lu", id);
    }
}

static void collect_groups(struct gid_list *l, gid_t rgid, gid_t egid,
                           const char *user, const struct passwd *pw, int real_only)
{
    if (!real_only) add_gid(l, egid);
    add_gid(l, rgid);
    if (user && pw) {
        struct group *gr;
        setgrent();
        while ((gr = getgrent()) != NULL) {
            if (gr->gr_gid == pw->pw_gid || in_group_list(gr->gr_mem, pw->pw_name))
                add_gid(l, gr->gr_gid);
        }
        endgrent();
    } else {
        int n = getgroups(0, NULL);
        if (n > 0) {
            gid_t *arr = cu_xmalloc((size_t)n * sizeof *arr);
            int m = getgroups(n, arr);
            int i;
            for (i = 0; i < m; i++) add_gid(l, arr[i]);
            free(arr);
        }
    }
}

int main(int argc, char **argv)
{
    int opt, gflag = 0, Gflag = 0, uflag = 0, nflag = 0, rflag = 0, zero = 0, Zflag = 0;
    const char *user = NULL;
    struct passwd *pw = NULL;
    uid_t ruid, euid_;
    gid_t rgid, egid;
    struct gid_list gl = { NULL, 0, 0 };

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "GgnruzZ")) != -1) {
        switch (opt) {
        case 'G': Gflag = 1; break;
        case 'g': gflag = 1; break;
        case 'n': nflag = 1; break;
        case 'r': rflag = 1; break;
        case 'u': uflag = 1; break;
        case 'z': zero = 1; break;
        case 'Z': Zflag = 1; break;
        default: return 2;
        }
    }
    if (gflag + Gflag + uflag > 1 || optind + 1 < argc) {
        cu_error(2, 0, "usage: id [user] | id -G [-n] [user] | id -g|-u [-nr] [user]");
        return 2;
    }
    if (nflag && !(gflag || Gflag || uflag)) {
        cu_error(2, 0, "-n requires -g, -G, or -u");
        return 2;
    }
    if (rflag && !(gflag || Gflag || uflag)) {
        cu_error(0, 0, "printing only names or real IDs requires -u, -g, or -G");
        return 1;
    }
    if (optind < argc) user = argv[optind];
    if (Zflag) {
        FILE *fp;
        char buf[4096];
        size_t n;
        if (user) {
            cu_error(0, 0, "cannot print security context when user specified");
            return 1;
        }
        fp = fopen("/proc/self/attr/current", "r");
        if (!fp) { cu_error(0, errno, "/proc/self/attr/current"); return 1; }
        n = fread(buf, 1, sizeof buf - 1, fp);
        fclose(fp);
        while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\0')) n--;
        buf[n] = '\0';
        fputs(buf, stdout);
        putchar(zero ? '\0' : '\n');
        return finish();
    }

    if (user) {
        pw = getpwnam(user);
        if (!pw) {
            cu_error(0, 0, "no such user: '%s'", user);
            return 1;
        }
        ruid = euid_ = pw->pw_uid;
        rgid = egid = pw->pw_gid;
    } else {
        ruid = getuid();
        euid_ = geteuid();
        rgid = getgid();
        egid = getegid();
    }

    if (uflag) {
        unsigned long v = (unsigned long)(rflag ? ruid : euid_);
        if (nflag) print_name_or_num(1, v);
        else printf("%lu", v);
        putchar(zero ? '\0' : '\n');
        return finish();
    }
    if (gflag) {
        unsigned long v = (unsigned long)(rflag ? rgid : egid);
        if (nflag) print_name_or_num(0, v);
        else printf("%lu", v);
        putchar(zero ? '\0' : '\n');
        return finish();
    }
    if (Gflag) {
        size_t i;
        collect_groups(&gl, rgid, egid, user, pw, rflag);
        for (i = 0; i < gl.n; i++) {
            if (i) putchar(' ');
            if (nflag) print_name_or_num(0, (unsigned long)gl.v[i]);
            else printf("%lu", (unsigned long)gl.v[i]);
        }
        putchar(zero ? '\0' : '\n');
        free(gl.v);
        return finish();
    }

    /* Default format. */
    printf("uid=%lu(", (unsigned long)ruid);
    print_name_or_num(1, (unsigned long)ruid);
    printf(") gid=%lu(", (unsigned long)rgid);
    print_name_or_num(0, (unsigned long)rgid);
    putchar(')');
    if (euid_ != ruid) {
        printf(" euid=%lu(", (unsigned long)euid_);
        print_name_or_num(1, (unsigned long)euid_);
        putchar(')');
    }
    if (egid != rgid) {
        printf(" egid=%lu(", (unsigned long)egid);
        print_name_or_num(0, (unsigned long)egid);
        putchar(')');
    }
    collect_groups(&gl, rgid, egid, user, pw, 0);
    printf(" groups=");
    {
        size_t i;
        for (i = 0; i < gl.n; i++) {
            if (i) putchar(',');
            printf("%lu(", (unsigned long)gl.v[i]);
            print_name_or_num(0, (unsigned long)gl.v[i]);
            putchar(')');
        }
    }
    putchar(zero ? '\0' : '\n');
    free(gl.v);
    return finish();
}
