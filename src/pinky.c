#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifndef CU_HAVE_UTMPX
#define CU_HAVE_UTMPX 0
#endif
#if CU_HAVE_UTMPX
#include <utmpx.h>
#else
#include <utmp.h>
#endif

static char *field_str(const char *src, size_t len)
{
    size_t n = 0;
    while (n < len && src[n] != '\0') n++;
    return cu_xstrndup(src, n);
}

static char tty_state(const char *line)
{
    char path[512];
    int fd;
    if (snprintf(path, sizeof path, "/dev/%s", line) >= (int)sizeof path)
        return '?';
    fd = open(path, O_WRONLY | O_NOCTTY | O_NONBLOCK);
    if (fd >= 0) { close(fd); return '*'; }
    if (errno == EACCES) return '-';
    return '?';
}

static void idle_string(const char *line, char *buf, size_t cap)
{
    char path[512];
    struct stat st;
    time_t now = time(NULL);
    if (snprintf(path, sizeof path, "/dev/%s", line) >= (int)sizeof path) {
        snprintf(buf, cap, "?????");
        return;
    }
    if (stat(path, &st) != 0) {
        snprintf(buf, cap, "?????");
        return;
    }
    {
        long long idle = (long long)now - (long long)st.st_atime;
        if (idle < 0) idle = 0;
        if (idle < 60) snprintf(buf, cap, ".");
        else if (idle < 86400) {
            long long h = idle / 3600, m = (idle % 3600) / 60;
            if (h > 0) snprintf(buf, cap, "%02lld:%02lld", h, m);
            else snprintf(buf, cap, "%02lld", m);
        } else {
            snprintf(buf, cap, "%lldd", idle / 86400);
        }
    }
}

static int c_locale_time(void)
{
    const char *l = getenv("LC_ALL");
    if (!l || !*l) l = getenv("LC_TIME");
    if (!l || !*l) l = getenv("LANG");
    if (!l || !*l) return 1;
    return strcmp(l, "C") == 0 || strcmp(l, "POSIX") == 0;
}

static void format_time(time_t t, char *buf, size_t cap)
{
    struct tm *tm = localtime(&t);
    if (tm) strftime(buf, cap, c_locale_time() ? "%b %e %H:%M" : "%Y-%m-%d %H:%M", tm);
    else snprintf(buf, cap, "?");
}

static char *display_name(const char *user)
{
    struct passwd *pw = getpwnam(user);
    if (!pw || !pw->pw_gecos) return cu_xstrdup("");
    {
        const char *comma = strchr(pw->pw_gecos, ',');
        size_t n = comma ? (size_t)(comma - pw->pw_gecos) : strlen(pw->pw_gecos);
        return cu_xstrndup(pw->pw_gecos, n);
    }
}

static int in_users(char **users, int nusers, const char *user)
{
    int i;
    if (nusers == 0) return 1;
    for (i = 0; i < nusers; i++)
        if (strcmp(users[i], user) == 0) return 1;
    return 0;
}

static void show_short(const char *user, const char *line, time_t when,
                       const char *host, int opt_f, int opt_w, int opt_i,
                       int opt_q)
{
    char tbuf[64], ibuf[32];
    char tty[512];
    char state = tty_state(line);
    char *name;

    if (snprintf(tty, sizeof tty, "%c%s", state, line) >= (int)sizeof tty)
        return;
    format_time(when, tbuf, sizeof tbuf);
    idle_string(line, ibuf, sizeof ibuf);
    name = display_name(user);

    printf("%-8s ", user);
    if (!opt_w && !opt_i && !opt_q) printf("%-20s", name);
    printf("%-10s", tty);
    if (!opt_q) printf("%-7s", ibuf);
    fputs(tbuf, stdout);
    if (!opt_i && !opt_q && host && host[0] && strcmp(host, "local") != 0)
        printf(" %s", host);
    putchar('\n');
    free(name);
    (void)opt_f;
}

static void show_long(const char *user, int opt_b, int opt_h, int opt_p)
{
    struct passwd *pw = getpwnam(user);
    if (!pw) {
        cu_error(0, 0, "no such user: '%s'", user);
        return;
    }
    printf("Login name: %-28sIn real life:  %s\n", pw->pw_name,
           pw->pw_gecos ? pw->pw_gecos : "");
    if (!opt_b)
        printf("Directory: %-29sShell:  %s\n",
               pw->pw_dir ? pw->pw_dir : "",
               pw->pw_shell ? pw->pw_shell : "");
    if (!opt_h) {
        char path[1024];
        FILE *fp;
        if (snprintf(path, sizeof path, "%s/.project", pw->pw_dir ? pw->pw_dir : "") < (int)sizeof path &&
            (fp = fopen(path, "r")) != NULL) {
            char buf[4096];
            printf("Project:\n");
            while (fgets(buf, sizeof buf, fp)) fputs(buf, stdout);
            fclose(fp);
        }
    }
    if (!opt_p) {
        char path[1024];
        FILE *fp;
        if (snprintf(path, sizeof path, "%s/.plan", pw->pw_dir ? pw->pw_dir : "") < (int)sizeof path &&
            (fp = fopen(path, "r")) != NULL) {
            char buf[4096];
            printf("Plan:\n");
            while (fgets(buf, sizeof buf, fp)) fputs(buf, stdout);
            fclose(fp);
        }
    }
    putchar('\n');
}

int main(int argc, char **argv)
{
    int opt, opt_l = 0, opt_b = 0, opt_h = 0, opt_p = 0, opt_s = 0;
    int opt_f = 0, opt_w = 0, opt_i = 0, opt_q = 0;
    int nusers, i, status = 0;
    char **users;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "lbhpsfwiqD")) != -1) {
        switch (opt) {
        case 'l': opt_l = 1; break;
        case 'b': opt_b = 1; break;
        case 'h': opt_h = 1; break;
        case 'p': opt_p = 1; break;
        case 's': opt_s = 1; break;
        case 'f': opt_f = 1; break;
        case 'w': opt_w = 1; break;
        case 'i': opt_i = 1; break;
        case 'q': opt_q = 1; break;
        case 'D': break;
        default: return 1;
        }
    }
    (void)opt_s;
    nusers = argc - optind;
    users = argv + optind;

    if (opt_l) {
        if (nusers == 0) {
            cu_error(0, 0, "no username specified; at least one must be specified when using -l");
            return 1;
        }
        for (i = 0; i < nusers; i++) {
            if (getpwnam(users[i]) == NULL) {
                cu_error(0, 0, "no such user: '%s'", users[i]);
                status = 1;
                continue;
            }
            show_long(users[i], opt_b, opt_h, opt_p);
        }
    } else {
        if (!opt_f) {
            int timew = c_locale_time() ? 12 : 16;
            if (opt_q)
                printf("%-10s%-9s%-*s\n", "Login", "TTY", timew, "When");
            else if (opt_i)
                printf("%-10s%-9s%-7s%-*s\n", "Login", "TTY", "Idle", timew, "When");
            else if (opt_w)
                printf("%-10s%-9s%-7s%-*sWhere\n", "Login", "TTY", "Idle", timew + 1, "When");
            else
                printf("%-9s%-21s%-9s%-7s%-*sWhere\n", "Login", "Name", "TTY", "Idle", timew + 1, "When");
        }
#if CU_HAVE_UTMPX
        setutxent();
        {
            struct utmpx *u;
            while ((u = getutxent()) != NULL) {
                char *user, *line, *host;
                if (u->ut_type != USER_PROCESS) continue;
                user = field_str(u->ut_user, sizeof u->ut_user);
                line = field_str(u->ut_line, sizeof u->ut_line);
                if (!user[0] || !line[0] || !in_users(users, nusers, user)) {
                    free(user); free(line); continue;
                }
                host = "";
#if CU_HAVE_UT_HOST
                host = field_str(u->ut_host, sizeof u->ut_host);
#endif
                show_short(user, line, (time_t)u->ut_tv.tv_sec, host,
                           opt_f, opt_w, opt_i, opt_q);
#if CU_HAVE_UT_HOST
                if (host != (const char *)"") free((char *)host);
#endif
                free(user);
                free(line);
            }
        }
        endutxent();
#else
        {
            FILE *fp = fopen("/var/run/utmp", "r");
            struct utmp u;
            while (fp && fread(&u, sizeof u, 1, fp) == 1) {
                char *user = field_str(u.ut_name, sizeof u.ut_name);
                char *line = field_str(u.ut_line, sizeof u.ut_line);
                char *host = field_str(u.ut_host, sizeof u.ut_host);
                if (user[0] && line[0] && in_users(users, nusers, user))
                    show_short(user, line, (time_t)u.ut_time, host,
                               opt_f, opt_w, opt_i, opt_q);
                free(user); free(line); free(host);
            }
            if (fp) fclose(fp);
        }
#endif
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
