#define CU_NO_INIT_MACRO 1
#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdarg.h>
#include <stdint.h>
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

void cu_init_argv(int argc, char **argv)
{
    if (argc > 0) cu_init(argv[0]);
    cu_handle_early_args(argc, argv);
}

const char *cu_profile_name(void)
{
    return CU_PROFILE_NAME;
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

static int parse_block_size_value(const char *s, unsigned long long *out)
{
    char *ep;
    unsigned long long v, mult = 1;
    if (!s || !*s) return -1;
    errno = 0;
    v = strtoull(s, &ep, 10);
    if (errno || ep == s || v == 0) return -1;
    if (*ep) {
        if (strcmp(ep, "b") == 0) mult = 512;
        else if (strcmp(ep, "c") == 0) mult = 1;
        else if (strcmp(ep, "w") == 0) mult = 2;
        else if (strcmp(ep, "k") == 0 || strcmp(ep, "K") == 0 || strcmp(ep, "KiB") == 0) mult = 1024;
        else if (strcmp(ep, "KB") == 0) mult = 1000;
        else if (strcmp(ep, "m") == 0 || strcmp(ep, "M") == 0 || strcmp(ep, "MiB") == 0) mult = 1024ULL * 1024;
        else if (strcmp(ep, "MB") == 0) mult = 1000000ULL;
        else if (strcmp(ep, "g") == 0 || strcmp(ep, "G") == 0 || strcmp(ep, "GiB") == 0) mult = 1024ULL * 1024 * 1024;
        else if (strcmp(ep, "GB") == 0) mult = 1000000000ULL;
        else if (strcmp(ep, "t") == 0 || strcmp(ep, "T") == 0 || strcmp(ep, "TiB") == 0) mult = 1024ULL * 1024 * 1024 * 1024;
        else if (strcmp(ep, "TB") == 0) mult = 1000000000000ULL;
        else return -1;
    }
    if (v > UINT64_MAX / mult) return -1;
    *out = v * mult;
    return 0;
}

unsigned long long cu_block_size_env(const char *specific)
{
    const char *vars[4];
    int i;
    unsigned long long v = 0;
    vars[0] = specific;
    vars[1] = "BLOCK_SIZE";
    vars[2] = "BLOCKSIZE";
    vars[3] = NULL;
    for (i = 0; vars[i]; i++) {
        const char *s;
        if (!vars[i]) continue;
        s = getenv(vars[i]);
        if (s && parse_block_size_value(s, &v) == 0) return v;
    }
    return 0;
}

char *cu_slurp_fd(int fd, size_t *len_out)
{
    size_t cap = 8192, len = 0;
    char *buf = cu_xmalloc(cap + 1);
    for (;;) {
        ssize_t n;
        if (len == cap) {
            if (cap > (SIZE_MAX - 1) / 2) {
                free(buf);
                errno = ENOMEM;
                return NULL;
            }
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
    char buf[32];
    struct passwd *pw = getpwuid(uid);
    if (pw && pw->pw_name) return cu_xstrdup(pw->pw_name);
    snprintf(buf, sizeof buf, "%lu", (unsigned long)uid);
    return cu_xstrdup(buf);
}

char *cu_gid_name(gid_t gid)
{
    char buf[32];
    struct group *gr = getgrgid(gid);
    if (gr && gr->gr_name) return cu_xstrdup(gr->gr_name);
    snprintf(buf, sizeof buf, "%lu", (unsigned long)gid);
    return cu_xstrdup(buf);
}
