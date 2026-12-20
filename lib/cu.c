#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *cu_prog = "coreutils";

void cu_init(const char *argv0)
{
    const char *slash;
    if (!argv0) return;
    slash = strrchr(argv0, '/');
    cu_prog = slash ? slash + 1 : argv0;
}

void cu_error(int status, int errnum, const char *fmt, ...)
{
    va_list ap;
    fprintf(stderr, "%s: ", cu_prog);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    if (errnum)
        fprintf(stderr, ": %s", strerror(errnum));
    fputc('\n', stderr);
    if (status)
        exit(status);
}

void *cu_xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) cu_error(1, ENOMEM, "out of memory");
    return p;
}

void *cu_xcalloc(size_t n, size_t size)
{
    void *p = calloc(n ? n : 1, size ? size : 1);
    if (!p) cu_error(1, ENOMEM, "out of memory");
    return p;
}

void *cu_xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q) cu_error(1, ENOMEM, "out of memory");
    return q;
}

char *cu_xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = cu_xmalloc(n);
    memcpy(p, s, n);
    return p;
}

char *cu_xstrndup(const char *s, size_t n)
{
    char *p = cu_xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

ssize_t cu_write_all(int fd, const void *buf, size_t len)
{
    const char *p = buf;
    size_t done = 0;
    while (done < len) {
        ssize_t n = write(fd, p + done, len - done);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        done += (size_t)n;
    }
    return (ssize_t)done;
}

ssize_t cu_read_all(int fd, void *buf, size_t len)
{
    char *p = buf;
    size_t done = 0;
    while (done < len) {
        ssize_t n = read(fd, p + done, len - done);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) break;
        done += (size_t)n;
    }
    return (ssize_t)done;
}

int cu_parse_ll(const char *s, long long *out)
{
    const char *p = s;
    char *end;
    long long v;
    int neg = 0;

    if (!s || !*s) return -1;
    if (*p == '+' || *p == '-') {
        neg = (*p == '-');
        p++;
    }
    if (!*p) return -1;
    for (end = (char *)p; *end; end++)
        if (*end < '0' || *end > '9') return -1;
    errno = 0;
    v = strtoll(s, &end, 10);
    if (errno == ERANGE || *end != '\0') return -1;
    (void)neg;
    if (out) *out = v;
    return 0;
}

char *cu_slurp_fd(int fd, size_t *len_out)
{
    size_t cap = 8192, len = 0;
    char *buf = cu_xmalloc(cap + 1);
    for (;;) {
        ssize_t n;
        if (len == cap) {
            cap *= 2;
            buf = cu_xrealloc(buf, cap + 1);
        }
        n = read(fd, buf + len, cap - len);
        if (n < 0) {
            if (errno == EINTR) continue;
            free(buf);
            return NULL;
        }
        if (n == 0) break;
        len += (size_t)n;
    }
    buf[len] = '\0';
    if (len_out) *len_out = len;
    return buf;
}

int cu_write_file(const char *path, const void *data, size_t len, mode_t mode)
{
    int fd;
    if (strcmp(path, "-") == 0) {
        return cu_write_all(STDOUT_FILENO, data, len) < 0 ? -1 : 0;
    }
    fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, mode);
    if (fd < 0) return -1;
    if (cu_write_all(fd, data, len) < 0) {
        int e = errno;
        close(fd);
        errno = e;
        return -1;
    }
    if (close(fd) < 0) return -1;
    return 0;
}

char *cu_uid_name(uid_t uid)
{
    static char buf[32];
    struct passwd *pw = getpwuid(uid);
    if (pw && pw->pw_name) return pw->pw_name;
    snprintf(buf, sizeof buf, "%lu", (unsigned long)uid);
    return buf;
}

char *cu_gid_name(gid_t gid)
{
    static char buf[32];
    struct group *gr = getgrgid(gid);
    if (gr && gr->gr_name) return gr->gr_name;
    snprintf(buf, sizeof buf, "%lu", (unsigned long)gid);
    return buf;
}
