/* Compatibility wrappers for building ufo_coreutils with alibc. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <signal.h>
#include <unistd.h>

#include "alibc/fs.h"
#include "alibc/process.h"
#include "alibc/stdlib.h"
#include "alibc/unistd.h"

int compat_alibc_open(const char *path, int flags, ...)
{
    mode_t mode = 0;
    int known = O_ACCMODE | O_CREAT | O_EXCL | O_TRUNC | O_APPEND;
    int af = 0;

    if (flags & (O_CREAT
#ifdef O_TMPFILE
                 | O_TMPFILE
#endif
                )) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }

    /* If the caller uses a flag that the alibc POSIX backend does not
     * translate, fall back to the system open() instead of dropping it. */
    if (flags & ~known)
        return open(path, flags, mode);

    switch (flags & O_ACCMODE) {
    case O_RDONLY: af |= ALIBC_O_RDONLY; break;
    case O_WRONLY: af |= ALIBC_O_WRONLY; break;
    case O_RDWR: af |= ALIBC_O_RDWR; break;
    default: return open(path, flags, mode);
    }
    if (flags & O_CREAT) af |= ALIBC_O_CREAT;
    if (flags & O_EXCL) af |= ALIBC_O_EXCL;
    if (flags & O_TRUNC) af |= ALIBC_O_TRUNC;
    if (flags & O_APPEND) af |= ALIBC_O_APPEND;
    return alibc_open(path, af, (int)mode);
}

extern char **environ;

int compat_alibc_execvp(const char *file, char *const argv[])
{
    const char *path;
    char *copy, *p;
    int saw_eacces = 0;

    if (file == NULL || *file == '\0') {
        errno = ENOENT;
        return -1;
    }
    if (strchr(file, '/') != NULL)
        return alibc_execve(file, argv, environ);

    path = alibc_getenv("PATH");
    if (path == NULL || *path == '\0')
        path = "/bin:/usr/bin";
    copy = strdup(path);
    if (copy == NULL) {
        errno = ENOMEM;
        return -1;
    }
    for (p = copy; ; ) {
        char *end = strchr(p, ':');
        const char *dir;
        size_t dl, fl, total;
        char *full;

        if (end != NULL) *end = '\0';
        dir = *p != '\0' ? p : ".";
        dl = strlen(dir);
        fl = strlen(file);
        total = dl + 1 + fl + 1;
        full = malloc(total);
        if (full == NULL) {
            free(copy);
            errno = ENOMEM;
            return -1;
        }
        memcpy(full, dir, dl);
        full[dl] = '/';
        memcpy(full + dl + 1, file, fl + 1);
        (void)alibc_execve(full, argv, environ);
        if (errno == EACCES) saw_eacces = 1;
        else if (errno == ENOEXEC) {
            free(full);
            free(copy);
            return -1;
        }
        free(full);
        if (end == NULL) break;
        p = end + 1;
    }
    free(copy);
    (void)alibc_execve(file, argv, environ);
    if (errno == ENOENT && saw_eacces) errno = EACCES;
    return -1;
}

uid_t compat_alibc_getuid(void) { return (uid_t)alibc_getuid(); }
gid_t compat_alibc_getgid(void) { return (gid_t)alibc_getgid(); }
uid_t compat_alibc_geteuid(void) { return (uid_t)alibc_geteuid(); }
gid_t compat_alibc_getegid(void) { return (gid_t)alibc_getegid(); }

char *compat_alibc_getcwd(char *buf, size_t size)
{
    if (buf == NULL || size == 0)
        return getcwd(buf, size);
    return alibc_getcwd(buf, size) == 0 ? buf : NULL;
}

DIR *compat_alibc_opendir(const char *path)
{
    return (DIR *)alibc_opendir(path);
}

struct dirent *compat_alibc_readdir(DIR *dir)
{
    static struct dirent out;
    const alibc_dirent_t *e = alibc_readdir((alibc_DIR)dir);

    if (e == NULL)
        return NULL;
    memset(&out, 0, sizeof out);
    {
        size_t i = 0;
        while (i < sizeof out.d_name - 1 && e->d_name[i] != '\0') {
            out.d_name[i] = e->d_name[i];
            i++;
        }
        out.d_name[i] = '\0';
    }
    return &out;
}

int compat_alibc_closedir(DIR *dir)
{
    return alibc_closedir((alibc_DIR)dir);
}

static unsigned long mask_from_sigset(const sigset_t *set)
{
    unsigned long mask = 0;
    for (int sig = 1; sig <= 64; sig++) {
        if (sigismember(set, sig) == 1) mask |= 1UL << (sig - 1);
    }
    return mask;
}

static void mask_to_sigset(unsigned long mask, sigset_t *set)
{
    sigemptyset(set);
    for (int sig = 1; sig <= 64; sig++) {
        if (mask & (1UL << (sig - 1))) sigaddset(set, sig);
    }
}

int compat_alibc_sigaction(int sig, const struct sigaction *act, struct sigaction *oact)
{
    alibc_sigaction_t a, oa;
    const alibc_sigaction_t *ap = NULL;
    if (act) {
        memset(&a, 0, sizeof a);
        a.handler = act->sa_handler;
        a.mask = mask_from_sigset(&act->sa_mask);
        a.flags = act->sa_flags & (ALIBC_SA_NOCLDSTOP | ALIBC_SA_NOCLDWAIT |
                                   ALIBC_SA_SIGINFO | ALIBC_SA_RESTART |
                                   ALIBC_SA_NODEFER | ALIBC_SA_RESETHAND);
        ap = &a;
    }
    int r = alibc_sigaction(sig, ap, oact ? &oa : NULL);
    if (r == 0 && oact) {
        memset(oact, 0, sizeof *oact);
        oact->sa_handler = oa.handler;
        oact->sa_flags = oa.flags;
        mask_to_sigset(oa.mask, &oact->sa_mask);
    }
    return r;
}

int compat_alibc_sigemptyset(sigset_t *set) { return sigemptyset(set); }
int compat_alibc_sigfillset(sigset_t *set) { return sigfillset(set); }
int compat_alibc_sigaddset(sigset_t *set, int sig) { return sigaddset(set, sig); }
int compat_alibc_sigdelset(sigset_t *set, int sig) { return sigdelset(set, sig); }
int compat_alibc_sigismember(const sigset_t *set, int sig) { return sigismember(set, sig); }
