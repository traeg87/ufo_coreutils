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
        if (strlen(dot + 1) != 2 || parse_digits(dot + 1, 2, &sec) != 0 || sec > 60)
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
    if (mon < 1 || mon > 12 || day < 1 ||
        day > ((mon == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) ? 29 :
               (mon == 2 ? 28 : (mon == 4 || mon == 6 || mon == 9 || mon == 11) ? 30 : 31)) ||
        hour > 23 || min > 59)
        return -1;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = year - 1900;
    tm.tm_mon = mon - 1;
    tm.tm_mday = day;
    tm.tm_hour = hour;
    tm.tm_min = min;
    tm.tm_sec = sec;
    tm.tm_isdst = -1;
    errno = 0;
    ts->tv_sec = mktime(&tm);
    if (ts->tv_sec == (time_t)-1 && errno != 0) return -1;
    ts->tv_nsec = 0;
    return 0;
}


static int is_leap(int y)
{
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static int days_in_month(int y, int m)
{
    static const int md[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m == 2 && is_leap(y)) return 29;
    return md[m - 1];
}

static long long days_from_civil(int y, int m, int d)
{
    long long yy = y - (m <= 2);
    long long era = (yy >= 0 ? yy : yy - 399) / 400;
    unsigned yoe = (unsigned)(yy - era * 400);
    unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long long)doe - 719468;
}

/* Parse the POSIX touch -d form: YYYY-MM-DD[T ]hh:mm:ss[.frac][Z]. */
static int parse_iso_time(const char *s, struct timespec *ts)
{
    const char *p = s;
    int year = 0, mon, day, hour, min, sec;
    int ndig = 0;
    long nsec = 0;
    int utc = 0;
    int mdays;

    while (*p >= '0' && *p <= '9') {
        if (ndig < 9) year = year * 10 + (*p - '0');
        ndig++;
        p++;
    }
    if (ndig < 4 || *p != '-') return -1;
    p++;
    if (parse_digits(p, 2, &mon) != 0 || p[2] != '-') return -1;
    p += 3;
    if (parse_digits(p, 2, &day) != 0) return -1;
    p += 2;
    if (*p != 'T' && *p != ' ') return -1;
    p++;
    if (parse_digits(p, 2, &hour) != 0 || p[2] != ':') return -1;
    p += 3;
    if (parse_digits(p, 2, &min) != 0 || p[2] != ':') return -1;
    p += 3;
    if (parse_digits(p, 2, &sec) != 0) return -1;
    p += 2;
    if (*p == '.' || *p == ',') {
        int scale = 100000000;
        p++;
        if (!(*p >= '0' && *p <= '9')) return -1;
        while (*p >= '0' && *p <= '9') {
            if (scale > 0) { nsec += (*p - '0') * scale; scale /= 10; }
            p++;
        }
    }
    if (*p == 'Z') { utc = 1; p++; }
    if (*p != '\0') return -1;
    if (mon < 1 || mon > 12 || day < 1 || hour > 23 || min > 59 || sec > 60)
        return -1;
    mdays = days_in_month(year, mon);
    if (day > mdays) return -1;

    if (utc) {
        long long days = days_from_civil(year, mon, day);
        long long secs = days * 86400LL + hour * 3600LL + min * 60LL + sec;
        time_t t = (time_t)secs;
        if ((long long)t != secs) return -1;
        ts->tv_sec = t;
    } else {
        struct tm tm;
        memset(&tm, 0, sizeof tm);
        tm.tm_year = year - 1900;
        tm.tm_mon = mon - 1;
        tm.tm_mday = day;
        tm.tm_hour = hour;
        tm.tm_min = min;
        tm.tm_sec = sec;
        tm.tm_isdst = -1;
        errno = 0;
        ts->tv_sec = mktime(&tm);
        if (ts->tv_sec == (time_t)-1 && errno != 0) return -1;
    }
    ts->tv_nsec = nsec;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    int a_only = 0, m_only = 0, no_create = 0, no_deref = 0;
    const char *ref_file = NULL, *time_str = NULL, *date_str = NULL;
    struct timespec base[2] = {{0, 0}, {0, 0}};
    struct timespec now_ts;
    int have_base = 0;
    int do_atime, do_mtime;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "achmr:t:d:")) != -1) {
        switch (opt) {
        case 'a': a_only = 1; break;
        case 'c': no_create = 1; break;
        case 'h': no_deref = 1; break;
        case 'm': m_only = 1; break;
        case 'r': ref_file = optarg; time_str = NULL; date_str = NULL; break;
        case 't': time_str = optarg; ref_file = NULL; date_str = NULL; break;
        case 'd': date_str = optarg; ref_file = NULL; time_str = NULL; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        cu_error(2, 0, "usage: touch [-acm] [-r ref_file | -t time | -d date_time] file...");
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
    } else if (date_str) {
        struct timespec ts;
        if (parse_iso_time(date_str, &ts) != 0) {
            cu_error(0, 0, "invalid date/time '%s'", date_str);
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
            times[0].tv_sec = base[0].tv_sec;
            times[0].tv_nsec = base[0].tv_nsec;
        } else {
            times[0].tv_sec = 0; times[0].tv_nsec = UTIME_NOW;
        }
        if (!do_mtime) {
            times[1].tv_sec = 0; times[1].tv_nsec = UTIME_OMIT;
        } else if (have_base) {
            times[1].tv_sec = base[1].tv_sec;
            times[1].tv_nsec = base[1].tv_nsec;
        } else {
            times[1].tv_sec = 0; times[1].tv_nsec = UTIME_NOW;
        }
        for (;;) {
            if (utimensat(AT_FDCWD, argv[i], times, no_deref ? AT_SYMLINK_NOFOLLOW : 0) == 0) break;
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
