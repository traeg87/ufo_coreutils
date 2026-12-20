#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utmpx.h>

#if defined(__GLIBC__) || defined(__linux__)
extern int utmpxname(const char *);
#endif

static int opt_m, opt_T, opt_u, opt_q, opt_H;
static int status;

static void copy_field(char *dst, size_t cap, const char *src, size_t srclen)
{
    size_t n = 0;
    while (n < srclen && n + 1 < cap && src[n] != '\0') {
        dst[n] = src[n];
        n++;
    }
    dst[n] = '\0';
}

static char tty_state(const char *line)
{
    char path[512];
    int fd;
    if (strlen(line) + 6 >= sizeof path) return '?';
    snprintf(path, sizeof path, "/dev/%s", line);
    fd = open(path, O_WRONLY | O_NOCTTY | O_NONBLOCK);
    if (fd >= 0) { close(fd); return '+'; }
    if (errno == EACCES) return '-';
    return '?';
}

static void idle_string(const char *line, char *buf, size_t cap)
{
    char path[512];
    struct stat st;
    time_t now = time(NULL);
    if (strlen(line) + 6 >= sizeof path) { snprintf(buf, cap, "?"); return; }
    snprintf(path, sizeof path, "/dev/%s", line);
    if (stat(path, &st) != 0) { snprintf(buf, cap, "?"); return; }
    {
        long long idle = (long long)now - (long long)st.st_atime;
        if (idle < 0) idle = 0;
        if (idle < 60) snprintf(buf, cap, ".");
        else if (idle < 86400) {
            long long h = idle / 3600, m = (idle % 3600) / 60;
            if (h > 0) snprintf(buf, cap, "%02lld:%02lld", h, m);
            else snprintf(buf, cap, "%02lld", m);
        } else snprintf(buf, cap, "old");
    }
}

static void print_header(void)
{
    printf("%-8s ", "NAME");
    if (opt_T) printf("%s ", "ST");
    printf("%-12s %-16s", "LINE", "TIME");
    if (opt_u) printf(" %-6s %-8s", "IDLE", "PID");
    printf(" COMMENT\n");
}

static void print_user(const struct utmpx *u)
{
    char tbuf[64];
    time_t t = (time_t)u->ut_tv.tv_sec;
    struct tm *tm = localtime(&t);
    char line[256], user[256];
    copy_field(line, sizeof line, u->ut_line, sizeof u->ut_line);
    copy_field(user, sizeof user, u->ut_user, sizeof u->ut_user);
    if (tm) strftime(tbuf, sizeof tbuf, "%Y-%m-%d %H:%M", tm);
    else strcpy(tbuf, "?");
    printf("%-8s ", user);
    if (opt_T) printf("%c ", tty_state(line));
    printf("%-12s %-16s", line, tbuf);
    if (opt_u) {
        char ibuf[32];
        idle_string(line, ibuf, sizeof ibuf);
        printf(" %-6s %-8ld", ibuf, (long)u->ut_pid);
    }
    if (u->ut_host[0] != '\0') {
        char host[256];
        copy_field(host, sizeof host, u->ut_host, sizeof u->ut_host);
        printf(" (%s)", host);
    }
    putchar('\n');
}

int main(int argc, char **argv)
{
    int opt;
    const char *file = NULL;
    char ttyline[256];
    int have_tty = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "mTuqH")) != -1) {
        switch (opt) {
        case 'm': opt_m = 1; break;
        case 'T': opt_T = 1; break;
        case 'u': opt_u = 1; break;
        case 'q': opt_q = 1; break;
        case 'H': opt_H = 1; break;
        default: return 1;
        }
    }
    if (argc - optind == 2 && strcmp(argv[optind], "am") == 0 &&
        (strcmp(argv[optind + 1], "i") == 0 || strcmp(argv[optind + 1], "I") == 0)) {
        opt_m = 1;
    } else if (argc - optind == 1) {
        file = argv[optind];
    } else if (argc - optind > 0) {
        cu_error(1, 0, "usage: who [-mTuqH] [file]");
        return 1;
    }
    if (opt_m) {
        const char *tn = ttyname(STDIN_FILENO);
        if (tn) {
            if (strncmp(tn, "/dev/", 5) == 0) tn += 5;
            snprintf(ttyline, sizeof ttyline, "%s", tn);
            have_tty = 1;
        }
    }
    if (file) {
#if defined(__GLIBC__) || defined(__linux__) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) || defined(__DragonFly__) || defined(__APPLE__)
        if (utmpxname(file) != 0) {
            cu_error(1, errno, "%s", file);
            return 1;
        }
#else
        cu_error(1, 0, "alternate utmp file not supported");
        return 1;
#endif
    }
    setutxent();
    if (opt_q) {
        int count = 0;
        struct utmpx *u;
        int first = 1;
        while ((u = getutxent()) != NULL) {
            char user[256], line[256];
            if (u->ut_type != USER_PROCESS) continue;
            copy_field(user, sizeof user, u->ut_user, sizeof u->ut_user);
            copy_field(line, sizeof line, u->ut_line, sizeof u->ut_line);
            if (opt_m && (!have_tty || strcmp(line, ttyline) != 0)) continue;
            if (!first) putchar(' ');
            fputs(user, stdout);
            first = 0;
            count++;
        }
        printf("\n# users=%d\n", count);
        endutxent();
        if (fflush(stdout) != 0) { cu_error(0, errno, "write error"); return 1; }
        return status;
    }
    if (opt_H) print_header();
    {
        struct utmpx *u;
        while ((u = getutxent()) != NULL) {
            char line[256];
            if (u->ut_type != USER_PROCESS) continue;
            copy_field(line, sizeof line, u->ut_line, sizeof u->ut_line);
            if (opt_m && (!have_tty || strcmp(line, ttyline) != 0)) continue;
            print_user(u);
        }
    }
    endutxent();
    if (fflush(stdout) != 0) { cu_error(0, errno, "write error"); return 1; }
    return status;
}
