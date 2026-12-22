#include "cu.h"

#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern int chroot(const char *);
#if defined(__linux__)
extern int setgroups(size_t, const gid_t *);
#else
extern int setgroups(int, const gid_t *);
#endif

int main(int argc, char **argv)
{
    const char *userspec = NULL, *groupspec = NULL;
    int skip_chdir = 0, i = 1, endopts = 0;
    const char *root, *cmd;
    char **cargv;

    cu_init(argv[0]);
    for (; i < argc; i++) {
        const char *a = argv[i];
        if (!endopts && strcmp(a, "--") == 0) { endopts = 1; continue; }
        if (!endopts && strncmp(a, "--userspec=", 11) == 0) { userspec = a + 11; continue; }
        if (!endopts && strcmp(a, "--userspec") == 0) {
            if (i + 1 >= argc) { cu_error(125, 0, "option '--userspec' requires an argument"); return 125; }
            userspec = argv[++i];
            continue;
        }
        if (!endopts && strncmp(a, "--groups=", 9) == 0) { groupspec = a + 9; continue; }
        if (!endopts && strcmp(a, "--skip-chdir") == 0) { skip_chdir = 1; continue; }
        if (!endopts && a[0] == '-' && a[1] == '-') {
            cu_error(125, 0, "unrecognized option '%s'", a);
            return 125;
        }
        if (!endopts && a[0] == '-' && a[1] != '\0') {
            cu_error(125, 0, "unrecognized option '%s'", a);
            return 125;
        }
        break;
    }
    if (i >= argc) {
        cu_error(1, 0, "missing operand");
        return 1;
    }
    root = argv[i++];
    if (i < argc) {
        cmd = argv[i];
        cargv = &argv[i];
    } else {
        cmd = getenv("SHELL");
        if (!cmd || !*cmd) cmd = "/bin/sh";
        cargv = cu_xmalloc(2 * sizeof *cargv);
        cargv[0] = (char *)cmd;
        cargv[1] = NULL;
    }

    if (chroot(root) != 0) {
        cu_error(0, errno, "cannot change root directory to '%s'", root);
        return 125;
    }
    if (!skip_chdir && chdir("/") != 0) {
        cu_error(0, errno, "cannot chdir to root directory");
        return 125;
    }

    if (userspec || groupspec) {
        uid_t uid = geteuid();
        gid_t gid = getegid();
        if (userspec) {
            char *copy = cu_xstrdup(userspec);
            char *colon = strchr(copy, ':');
            struct passwd *pw;
            struct group *gr;
            if (colon) *colon++ = '\0';
            if (copy[0]) {
                pw = getpwnam(copy);
                if (pw) { uid = pw->pw_uid; if (!colon) gid = pw->pw_gid; }
                else {
                    char *end;
                    unsigned long v = strtoul(copy, &end, 10);
                    if (*end) { cu_error(0, 0, "invalid user '%s'", copy); free(copy); return 125; }
                    uid = (uid_t)v;
                }
            }
            if (colon && *colon) {
                gr = getgrnam(colon);
                if (gr) gid = gr->gr_gid;
                else {
                    char *end;
                    unsigned long v = strtoul(colon, &end, 10);
                    if (*end) { cu_error(0, 0, "invalid group '%s'", colon); free(copy); return 125; }
                    gid = (gid_t)v;
                }
            }
            free(copy);
        }
        if (groupspec) {
            gid_t *list = NULL;
            size_t n = 0, cap = 0;
            char *copy = cu_xstrdup(groupspec);
            char *tok = copy;
            while (tok && *tok) {
                char *comma = strchr(tok, ',');
                if (comma) *comma++ = '\0';
                if (*tok) {
                    struct group *gr = getgrnam(tok);
                    gid_t g;
                    if (gr) g = gr->gr_gid;
                    else {
                        char *end;
                        unsigned long v = strtoul(tok, &end, 10);
                        if (*end) { cu_error(0, 0, "invalid group '%s'", tok); free(copy); free(list); return 125; }
                        g = (gid_t)v;
                    }
                    if (n == cap) { cap = cap ? cap * 2 : 8; list = cu_xrealloc(list, cap * sizeof *list); }
                    list[n++] = g;
                }
                tok = comma;
            }
            free(copy);
            if (setgroups(n, list) != 0) {
                cu_error(0, errno, "cannot set groups");
                free(list);
                return 125;
            }
            free(list);
        } else if (userspec) {
            if (setgroups(0, NULL) != 0 && errno != EPERM) {
                cu_error(0, errno, "cannot set groups");
                return 125;
            }
        }
        if (setgid(gid) != 0) { cu_error(0, errno, "cannot set group ID"); return 125; }
        if (setuid(uid) != 0) { cu_error(0, errno, "cannot set user ID"); return 125; }
    }

    execvp(cmd, cargv);
    {
        int e = errno;
        cu_error(0, e, "failed to run command '%s'", cmd);
        return e == ENOENT ? 127 : 126;
    }
}
