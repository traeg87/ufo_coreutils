#include "cu.h"

#include <errno.h>
#include <locale.h>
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

static int days_in_month(int year, int mon)
{
    static const int md[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return mon == 2 && leap ? 29 : md[mon - 1];
}

static int parse_setdate(const char *s, time_t *out)
{
    size_t len = strlen(s);
    size_t mainlen = len;
    const char *dot = strchr(s, '.');
    int mon, day, hour, min, year, cc, yy, sec = 0;
    struct tm tm;
    time_t now;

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
        {
            struct tm *lt = localtime(&now);
            year = lt ? lt->tm_year + 1900 : 1970;
        }
    } else if (mainlen == 10) {
        /* mmddhhmm[cc]yy: two-digit year comes last. */
        if (parse_digits(s, 2, &mon) || parse_digits(s + 2, 2, &day) ||
            parse_digits(s + 4, 2, &hour) || parse_digits(s + 6, 2, &min) ||
            parse_digits(s + 8, 2, &yy))
            return -1;
        year = yy >= 69 ? 1900 + yy : 2000 + yy;
    } else if (mainlen == 12) {
        /* mmddhhmmccyy: century and year come last. */
        if (parse_digits(s, 2, &mon) || parse_digits(s + 2, 2, &day) ||
            parse_digits(s + 4, 2, &hour) || parse_digits(s + 6, 2, &min) ||
            parse_digits(s + 8, 2, &cc) || parse_digits(s + 10, 2, &yy))
            return -1;
        year = cc * 100 + yy;
    } else {
        return -1;
    }
    if (mon < 1 || mon > 12 || day < 1 || day > days_in_month(year, mon) ||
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
    *out = mktime(&tm);
    return *out == (time_t)-1 ? -1 : 0;
}

static int print_format(const char *fmt, const struct tm *tm)
{
    size_t cap = 256;
    for (;;) {
        char *buf = cu_xmalloc(cap);
        size_t n = strftime(buf, cap, fmt, tm);
        if (n > 0 || *fmt == '\0') {
            fputs(buf, stdout);
            putchar('\n');
            free(buf);
            return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : -1;
        }
        free(buf);
        if (cap > SIZE_MAX / 2) { errno = ENOMEM; return -1; }
        cap *= 2;
    }
}

int main(int argc, char **argv)
{
    int opt, utc = 0;
    const char *operand = NULL;
    time_t now;
    struct tm *tm;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    while ((opt = getopt(argc, argv, "u")) != -1) {
        switch (opt) {
        case 'u': utc = 1; break;
        default: return 2;
        }
    }
    if (utc) {
        setenv("TZ", "UTC0", 1);
        tzset();
    }
    if (argc - optind > 1) {
        cu_error(2, 0, "usage: date [-u] [+format] | date [-u] mmddhhmm[[cc]yy][.ss]");
        return 2;
    }
    if (optind < argc) operand = argv[optind];
    if (operand && operand[0] != '+') {
        time_t t;
        if (parse_setdate(operand, &t) != 0) {
            cu_error(0, 0, "invalid date '%s'", operand);
            return 1;
        }
        {
            struct timespec ts;
            ts.tv_sec = t;
            ts.tv_nsec = 0;
            if (clock_settime(CLOCK_REALTIME, &ts) != 0) {
                cu_error(1, errno, "cannot set date");
                return 1;
            }
        }
        now = time(NULL);
        tm = localtime(&now);
        if (!tm) { cu_error(1, 0, "time conversion failed"); return 1; }
        if (print_format("%a %b %e %H:%M:%S %Z %Y", tm) != 0) {
            cu_error(0, errno, "write error");
            return 1;
        }
        return 0;
    }
    now = time(NULL);
    tm = localtime(&now);
    if (!tm) { cu_error(1, 0, "time conversion failed"); return 1; }
    if (operand) {
        if (print_format(operand + 1, tm) != 0) {
            cu_error(0, errno, "write error");
            return 1;
        }
    } else {
        if (print_format("%a %b %e %H:%M:%S %Z %Y", tm) != 0) {
            cu_error(0, errno, "write error");
            return 1;
        }
    }
    return 0;
}
