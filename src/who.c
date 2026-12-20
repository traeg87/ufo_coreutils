#include "cu.h"

#include <errno.h>
#include <fcntl.h>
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

/* Some libcs hide the less common utmpx type constants under strict POSIX
 * feature macros; the numeric values are the traditional ones. */
#ifndef RUN_LVL
#define RUN_LVL 1
#endif
#ifndef NEW_TIME
#define NEW_TIME 3
#endif
#ifndef OLD_TIME
#define OLD_TIME 4
#endif

#ifndef CU_HAVE_UTMPXNAME
#define CU_HAVE_UTMPXNAME 0
#endif
#ifndef CU_HAVE_UT_HOST
#define CU_HAVE_UT_HOST 0
#endif
#ifndef CU_UT_EXIT_FIELDS
#define CU_UT_EXIT_FIELDS 0
#endif
#if CU_HAVE_UTMPXNAME
extern int utmpxname(const char *);
#endif

static int opt_m, opt_T, opt_u, opt_q, opt_H;
static int opt_boot, opt_dead, opt_login, opt_proc, opt_run, opt_time, opt_all;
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

static void format_time(time_t t, char *buf, size_t cap)
{
    struct tm *tm = localtime(&t);
    if (tm) strftime(buf, cap, "%Y-%m-%d %H:%M", tm);
    else snprintf(buf, cap, "?");
}

#if CU_HAVE_UTMPX
static void print_user(const struct utmpx *u)
{
    char tbuf[64];
    char line[256], user[256];
    copy_field(line, sizeof line, u->ut_line, sizeof u->ut_line);
    copy_field(user, sizeof user, u->ut_user, sizeof u->ut_user);
    format_time((time_t)u->ut_tv.tv_sec, tbuf, sizeof tbuf);
    printf("%-8s ", user);
    if (opt_T) printf("%c ", tty_state(line));
    printf("%-12s %-16s", line, tbuf);
    if (opt_u) {
        char ibuf[32];
        idle_string(line, ibuf, sizeof ibuf);
        printf(" %-6s %-8ld", ibuf, (long)u->ut_pid);
    }
    if (opt_dead && u->ut_type == DEAD_PROCESS) {
#if CU_UT_EXIT_FIELDS == 1
        printf(" %d/%d", (int)u->ut_exit.e_termination,
               (int)u->ut_exit.e_exit);
#elif CU_UT_EXIT_FIELDS == 2
        printf(" %d/%d", (int)u->ut_exit.__e_termination,
               (int)u->ut_exit.__e_exit);
#endif
    }
#if CU_HAVE_UT_HOST
    if (u->ut_host[0] != '\0') {
        char host[256];
        copy_field(host, sizeof host, u->ut_host, sizeof u->ut_host);
        printf(" (%s)", host);
    }
#endif
    putchar('\n');
}

/* Print a BOOT_TIME/RUN_LVL/etc. style entry. */
static void print_record(const char *name, const char *line, const struct utmpx *u)
{
    char tbuf[64];
    format_time((time_t)u->ut_tv.tv_sec, tbuf, sizeof tbuf);
    printf("%-8s ", name);
    if (opt_T) printf("%c ", '?');
    printf("%-12s %-16s", line, tbuf);
    if (opt_u) printf(" %-6s %-8s", "", "");
    putchar('\n');
}

static int want_type(short type)
{
    int any_special = opt_boot || opt_dead || opt_login || opt_proc || opt_run || opt_time;
    if (opt_boot && type == BOOT_TIME) return 1;
    if (opt_dead && type == DEAD_PROCESS) return 1;
    if (opt_login && type == LOGIN_PROCESS) return 1;
    if (opt_proc && type == INIT_PROCESS) return 1;
    if (opt_run && type == RUN_LVL) return 1;
    if (opt_time && (type == NEW_TIME || type == OLD_TIME)) return 1;
    if (type == USER_PROCESS) return !any_special || opt_all;
    return 0;
}

#else /* !CU_HAVE_UTMPX: OpenBSD-style utmp.h with no type/pid fields */
static void legacy_user(const struct utmp *u)
{
    char tbuf[64], line[256], user[256];
    copy_field(line, sizeof line, u->ut_line, sizeof u->ut_line);
    copy_field(user, sizeof user, u->ut_name, sizeof u->ut_name);
    format_time(u->ut_time, tbuf, sizeof tbuf);
    printf("%-8s ", user);
    if (opt_T) printf("%c ", tty_state(line));
    printf("%-12s %-16s", line, tbuf);
    if (opt_u) {
        char ibuf[32];
        idle_string(line, ibuf, sizeof ibuf);
        printf(" %-6s %-8s", ibuf, "");
    }
    if (u->ut_host[0] != '\0') {
        char host[256];
        copy_field(host, sizeof host, u->ut_host, sizeof u->ut_host);
        printf(" (%s)", host);
    }
    putchar('\n');
}

static int legacy_main(const char *file, const char *ttyline, int have_tty)
{
    const char *path = file ? file : "/var/run/utmp";
    FILE *fp = fopen(path, "r");
    struct utmp u;
    int count = 0, first = 1;
    int any_special = opt_boot || opt_dead || opt_login || opt_proc ||
                      opt_run || opt_time;

    if (!fp && file) {
        cu_error(1, errno, "%s", file);
        return 1;
    }
    if (opt_q) {
        while (fp && fread(&u, sizeof u, 1, fp) == 1) {
            char user[256], line[256];
            if (!u.ut_name[0] || !u.ut_line[0]) continue;
            copy_field(user, sizeof user, u.ut_name, sizeof u.ut_name);
            copy_field(line, sizeof line, u.ut_line, sizeof u.ut_line);
            if (opt_m && (!have_tty || strcmp(line, ttyline) != 0)) continue;
            if (!first) putchar(' ');
            fputs(user, stdout);
            first = 0;
            count++;
        }
        printf("\n# users=%d\n", count);
        if (fp) fclose(fp);
        if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); return 1; }
        return status;
    }
    if (opt_H) print_header();
    while (fp && fread(&u, sizeof u, 1, fp) == 1) {
        char line[256];
        if (!u.ut_name[0] || !u.ut_line[0]) continue;
        copy_field(line, sizeof line, u.ut_line, sizeof u.ut_line);
        if (opt_m && (!have_tty || strcmp(line, ttyline) != 0)) continue;
        if (any_special && !opt_all) continue;
        legacy_user(&u);
    }
    if (fp) fclose(fp);
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); return 1; }
    return status;
}
#endif

int main(int argc, char **argv)
{
    int opt;
    const char *file = NULL;
    char ttyline[256];
    int have_tty = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "abdHlmpqrsTtuv")) != -1) {
        switch (opt) {
        case 'a':
            opt_boot = opt_dead = opt_login = opt_proc = opt_run = 1;
            opt_time = opt_T = opt_u = 1;
            opt_all = 1;
            break;
        case 'b': opt_boot = 1; break;
        case 'd': opt_dead = 1; break;
        case 'H': opt_H = 1; break;
        case 'l': opt_login = 1; break;
        case 'm': opt_m = 1; break;
        case 'p': opt_proc = 1; break;
        case 'q': opt_q = 1; break;
        case 'r': opt_run = 1; break;
        case 's': break;
        case 'T': opt_T = 1; break;
        case 't': opt_time = 1; break;
        case 'u': opt_u = 1; break;
        case 'v': break;
        default: return 1;
        }
    }
    if (argc - optind == 2 && strcmp(argv[optind], "am") == 0 &&
        (strcmp(argv[optind + 1], "i") == 0 || strcmp(argv[optind + 1], "I") == 0)) {
        opt_m = 1;
    } else if (argc - optind == 1) {
        file = argv[optind];
    } else if (argc - optind > 0) {
        cu_error(1, 0, "usage: who [-abdHlmpqrsTtuv] [file]");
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
#if !CU_HAVE_UTMPX
    return legacy_main(file, ttyline, have_tty);
#else
    if (file) {
#if CU_HAVE_UTMPXNAME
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
        if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); return 1; }
        return status;
    }
    if (opt_H) print_header();
    {
        struct utmpx *u;
        while ((u = getutxent()) != NULL) {
            char line[256];
            copy_field(line, sizeof line, u->ut_line, sizeof u->ut_line);
            if (opt_m && (!have_tty || strcmp(line, ttyline) != 0)) continue;
            if (!want_type(u->ut_type)) continue;
            if (u->ut_type == USER_PROCESS) {
                print_user(u);
            } else if (u->ut_type == BOOT_TIME) {
                print_record("system", "boot", u);
            } else if (u->ut_type == DEAD_PROCESS) {
                print_user(u);
            } else if (u->ut_type == LOGIN_PROCESS) {
                print_record("LOGIN", "login", u);
            } else if (u->ut_type == INIT_PROCESS) {
                print_record("INIT", "proc", u);
            } else if (u->ut_type == RUN_LVL) {
                char rl[16];
                size_t k;
                for (k = 0; k < sizeof u->ut_id && u->ut_id[k]; k++) rl[k] = u->ut_id[k];
                rl[k] = '\0';
                if (k == 0) snprintf(rl, sizeof rl, "%s", "?");
                print_record("run-level", rl, u);
            } else if (u->ut_type == NEW_TIME || u->ut_type == OLD_TIME) {
                print_record("clock", "change", u);
            }
        }
    }
    endutxent();
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); return 1; }
    return status;
#endif
}
