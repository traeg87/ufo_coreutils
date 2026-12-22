#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *read_current(void)
{
    FILE *fp = fopen("/proc/self/attr/current", "rb");
    char buf[1024];
    size_t n;
    if (!fp) return NULL;
    n = fread(buf, 1, sizeof buf - 1, fp);
    fclose(fp);
    if (n == 0) return NULL;
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\0' || buf[n - 1] == ' '))
        n--;
    buf[n] = '\0';
    return cu_xstrdup(buf);
}

static char *replace_context(const char *base, const char *user, const char *role,
                             const char *type, const char *range)
{
    char *copy = cu_xstrdup(base);
    char *parts[4];
    char *p = copy, *c;
    int n = 0;
    const char *u, *r, *t, *rg;
    size_t need;
    char *res;
    parts[n++] = p;
    while ((c = strchr(p, ':')) != NULL && n < 4) {
        *c = '\0';
        parts[n++] = c + 1;
        p = c + 1;
    }
    u = user ? user : (n > 0 ? parts[0] : "");
    r = role ? role : (n > 1 ? parts[1] : "");
    t = type ? type : (n > 2 ? parts[2] : "");
    rg = range ? range : (n > 3 ? parts[3] : "");
    need = strlen(u) + strlen(r) + strlen(t) + strlen(rg) + 8;
    res = cu_xmalloc(need);
    if (rg && *rg) snprintf(res, need, "%s:%s:%s:%s", u, r, t, rg);
    else snprintf(res, need, "%s:%s:%s", u, r, t);
    free(copy);
    return res;
}

static int set_exec_context(const char *ctx)
{
    int fd = open("/proc/self/attr/exec", O_WRONLY);
    ssize_t done;
    if (fd < 0) return -1;
    done = cu_write_all(fd, ctx, strlen(ctx));
    if (done < 0) { int e = errno; close(fd); errno = e; return -1; }
    if (close(fd) != 0) return -1;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, compute = 0;
    const char *user = NULL, *role = NULL, *type = NULL, *range = NULL;
    const char *context = NULL;
    int cmd_index;
    int modify = 0;
    char *target = NULL;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "cu:r:t:l:")) != -1) {
        switch (opt) {
        case 'c': compute = 1; break;
        case 'u': user = optarg; modify = 1; break;
        case 'r': role = optarg; modify = 1; break;
        case 't': type = optarg; modify = 1; break;
        case 'l': range = optarg; modify = 1; break;
        default: return 125;
        }
    }
    if (modify || compute) {
        if (optind >= argc) {
            cu_error(0, 0, "no command specified");
            return 125;
        }
        {
            char *cur = read_current();
            if (!cur) {
                cu_error(0, errno, "cannot get current context");
                return 125;
            }
            target = replace_context(cur, user, role, type, range);
            free(cur);
        }
        cmd_index = optind;
    } else if (optind == argc) {
        char *cur = read_current();
        if (!cur) {
            cu_error(0, errno, "cannot get current context");
            return 125;
        }
        printf("%s\n", cur);
        free(cur);
        return 0;
    } else if (argc - optind < 2) {
        cu_error(0, 0, "no command specified");
        return 125;
    } else {
        context = argv[optind];
        target = cu_xstrdup(context);
        cmd_index = optind + 1;
    }
    if (set_exec_context(target) != 0) {
        int e = errno;
        if (e == EINVAL) cu_error(0, e, "invalid context: '%s'", target);
        else cu_error(0, e, "failed to set context: '%s'", target);
        free(target);
        return 125;
    }
    execvp(argv[cmd_index], argv + cmd_index);
    {
        int e = errno;
        cu_error(0, e, "%s", argv[cmd_index]);
        free(target);
        return e == ENOENT ? 127 : 126;
    }
}
