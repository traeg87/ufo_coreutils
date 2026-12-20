#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int parse_digits(const char *s, int n, int *out)
{
    int v = 0, i;
    for (i = 0; i < n; i++) {
        if (s[i] < '0' || s[i] > '9') return -1;
        v = v * 10 + (s[i] - '0');
    }
    *out = v;
    return 0;
}

static int parse_touch_time(const char *s, struct timespec *ts)
{
    size_t len = strlen(s);
    size_t mainlen = len;
    const char *dot = strchr(s, '.');
    int sec = 0;
    int mon, day, hour, min, year;
    int yy, cc;
    time_t now;
    struct tm *lt;
    struct tm tm;

    if (dot) {
        mainlen = (size_t)(dot - s);
        if (strlen(dot + 1) != 2 || parse_digits(dot + 1, 2, &sec) != 0 || sec > 61)
            return -1;
    }
    if (mainlen == 8) {
        if (parse_digits(s, 2, &mon) || parse_digits(s + 2, 2, &day) ||
            parse_digits(s + 4, 2, &hour) || parse_digits(s + 6, 2, &min))
            return -1;
        now = time(NULL);
        lt = localtime(&now);
        year = lt ? lt->tm_year + 1900 : 1970;
    } else if (mainlen == 10) {
        if (parse_digits(s, 2, &yy) || parse_digits(s + 2, 2, &mon) ||
            parse_digits(s + 4, 2, &day) || parse_digits(s + 6, 2, &hour) ||
            parse_digits(s + 8, 2, &min))
            return -1;
        year = yy >= 69 ? 1900 + yy : 2000 + yy;
    } else if (mainlen == 12) {
        if (parse_digits(s, 2, &cc) || parse_digits(s + 2, 2, &yy) ||
            parse_digits(s + 4, 2, &mon) || parse_digits(s + 6, 2, &day) ||
            parse_digits(s + 8, 2, &hour) || parse_digits(s + 10, 2, &min))
            return -1;
        year = cc * 100 + yy;
    } else {
        return -1;
    }
    if (mon < 1 || mon > 12 || day < 1 || day > 31 || hour > 23 || min > 59)
        return -1;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = year - 1900;
    tm.tm_mon = mon - 1;
    tm.tm_mday = day;
    tm.tm_hour = hour;
    tm.tm_min = min;
    tm.tm_sec = sec;
    tm.tm_isdst = -1;
    ts->tv_sec = mktime(&tm);
    if (ts->tv_sec == (time_t)-1) return -1;
    ts->tv_nsec = 0;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    int a_only = 0, m_only = 0, no_create = 0;
    const char *ref_file = NULL, *time_str = NULL;
    struct timespec base[2];
    struct timespec now_ts;
    int have_base = 0;
    int do_atime, do_mtime;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "acmr:t:")) != -1) {
        switch (opt) {
        case 'a': a_only = 1; break;
        case 'c': no_create = 1; break;
        case 'm': m_only = 1; break;
        case 'r': ref_file = optarg; time_str = NULL; break;
        case 't': time_str = optarg; ref_file = NULL; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        cu_error(2, 0, "usage: touch [-acm] [-r ref_file | -t time] file...");
        return 2;
    }
    do_atime = !m_only || a_only;
    do_mtime = !a_only || m_only;

    if (ref_file) {
        struct stat st;
        if (stat(ref_file, &st) != 0) {
            cu_error(1, errno, "%s", ref_file);
            return 1;
        }
        base[0] = CU_ST_ATIM(&st);
        base[1] = CU_ST_MTIM(&st);
        have_base = 1;
    } else if (time_str) {
        struct timespec ts;
        if (parse_touch_time(time_str, &ts) != 0) {
            cu_error(0, 0, "invalid date/time '%s'", time_str);
            return 1;
        }
        base[0] = base[1] = ts;
        have_base = 1;
    } else {
        clock_gettime(CLOCK_REALTIME, &now_ts);
        base[0] = base[1] = now_ts;
        have_base = 0;
    }

    for (i = optind; i < argc; i++) {
        struct timespec times[2];
        int tries = 0;

        if (!do_atime) {
            times[0].tv_sec = 0; times[0].tv_nsec = UTIME_OMIT;
        } else if (have_base) {
            times[0] = base[0];
        } else {
            times[0].tv_sec = 0; times[0].tv_nsec = UTIME_NOW;
        }
        if (!do_mtime) {
            times[1].tv_sec = 0; times[1].tv_nsec = UTIME_OMIT;
        } else if (have_base) {
            times[1] = base[1];
        } else {
            times[1].tv_sec = 0; times[1].tv_nsec = UTIME_NOW;
        }
        for (;;) {
            if (utimensat(AT_FDCWD, argv[i], times, 0) == 0) break;
            if (errno == ENOENT && tries == 0) {
                if (no_create) break;
                {
                    int fd = open(argv[i], O_WRONLY | O_CREAT, 0666);
                    if (fd < 0) {
                        cu_error(0, errno, "cannot touch '%s'", argv[i]);
                        status = 1;
                        break;
                    }
                    close(fd);
                }
                tries++;
                continue;
            }
            if (no_create && errno == ENOENT) break;
            cu_error(0, errno, "cannot touch '%s'", argv[i]);
            status = 1;
            break;
        }
    }
    return status;
}
