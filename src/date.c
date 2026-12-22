#include "cu.h"

#include <errno.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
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

static int mktime_ok(struct tm *tm, time_t *out)
{
    errno = 0;
    *out = mktime(tm);
    if (*out == (time_t)-1 && errno != 0) return -1;
    return 0;
}

static int time_from_ll(long long v, time_t *out)
{
    time_t t = (time_t)v;
    if ((long long)t != v) return -1;
    *out = t;
    return 0;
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
    return mktime_ok(&tm, out);
}

static long long days_from_civil(int y, unsigned m, unsigned d)
{
    y -= m <= 2;
    {
        int era = (y >= 0 ? y : y - 399) / 400;
        unsigned yoe = (unsigned)(y - era * 400);
        unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
        unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        return (long long)era * 146097 + (long long)doe - 719468;
    }
}

static int month_name(const char *s)
{
    static const char *names[] = { "jan", "feb", "mar", "apr", "may", "jun",
                                   "jul", "aug", "sep", "oct", "nov", "dec" };
    int i;
    for (i = 0; i < 12; i++) {
        if ((s[0] | 32) == names[i][0] && (s[1] | 32) == names[i][1] &&
            (s[2] | 32) == names[i][2]) return i + 1;
    }
    return -1;
}

static int parse_date_expr(const char *s, time_t *out)
{
    char buf[256];
    char *p, *end;
    int n = 0, Y, M, D, h = 0, mi = 0, sec = 0;
    int is_utc = 0;

    if (strlen(s) >= sizeof buf) return -1;
    strcpy(buf, s);
    p = buf;
    while (*p == ' ' || *p == '\t') p++;
    end = p + strlen(p);
    while (end > p && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\n')) *--end = '\0';
    if (!*p) return -1;
    if (strcmp(p, "now") == 0) { *out = time(NULL); return 0; }
    if (strcmp(p, "yesterday") == 0) { *out = time(NULL) - 86400; return 0; }
    if (strcmp(p, "tomorrow") == 0) { *out = time(NULL) + 86400; return 0; }
    if (strcmp(p, "today") == 0) {
        time_t now = time(NULL);
        struct tm *lt = localtime(&now);
        struct tm tmv;
        if (!lt) return -1;
        tmv = *lt;
        tmv.tm_hour = tmv.tm_min = tmv.tm_sec = 0;
        tmv.tm_isdst = -1;
        return mktime_ok(&tmv, out);
    }
    if (p[0] == '@') {
        char *ep;
        long long v;
        errno = 0;
        v = strtoll(p + 1, &ep, 10);
        if (errno || ep == p + 1 || *ep != '\0') return -1;
        return time_from_ll(v, out);
    }
    if (sscanf(p, "%d-%d-%d%n", &Y, &M, &D, &n) == 3 && n > 0) {
        char *q = p + n;
        if (*q == 'T' || *q == ' ') {
            char *r = q + 1;
            int used = 0;
            while (*r == ' ') r++;
            if (sscanf(r, "%d:%d:%d%n", &h, &mi, &sec, &used) >= 2) {
                q = r + used;
            }
        }
        while (*q == ' ') q++;
        if (strcmp(q, "UTC") == 0 || strcmp(q, "GMT") == 0 || strcmp(q, "Z") == 0)
            is_utc = 1;
        else if (*q != '\0')
            return -1;
    } else {
        int mon = month_name(p);
        int used = 0;
        if (mon < 1) return -1;
        p += 3;
        while (*p == ' ') p++;
        if (sscanf(p, "%d%n", &D, &used) != 1) return -1;
        p += used;
        while (*p == ' ') p++;
        Y = 0;
        if (sscanf(p, "%d%n", &Y, &used) == 1) p += used;
        while (*p == ' ') p++;
        if (*p != '\0') return -1;
        if (Y == 0) {
            time_t now = time(NULL);
            struct tm *lt = localtime(&now);
            Y = lt ? lt->tm_year + 1900 : 1970;
        }
        if (Y < 100) Y += Y >= 69 ? 1900 : 2000;
        M = mon;
    }
    if (Y < 1 || Y > 9999 || M < 1 || M > 12 || D < 1 || D > days_in_month(Y, M) ||
        h < 0 || h > 23 || mi < 0 || mi > 59 || sec < 0 || sec > 60)
        return -1;
    if (is_utc) {
        long long days = days_from_civil(Y, (unsigned)M, (unsigned)D);
        return time_from_ll(days * 86400LL + h * 3600LL + mi * 60LL + sec, out);
    }
    {
        struct tm tmv;
        memset(&tmv, 0, sizeof tmv);
        tmv.tm_year = Y - 1900;
        tmv.tm_mon = M - 1;
        tmv.tm_mday = D;
        tmv.tm_hour = h;
        tmv.tm_min = mi;
        tmv.tm_sec = sec;
        tmv.tm_isdst = -1;
        return mktime_ok(&tmv, out);
    }
}

static long out_nsec;

static int print_format(const char *fmt, const struct tm *tm)
{
    size_t cap = 256;
    size_t flen = strlen(fmt);
    size_t guard = flen * 32 + 65536;
    char *safe = cu_xmalloc(flen + 1);
    const char *fp = fmt;
    size_t sp = 0;
    char ns9[16], z[16], zc[16];
    while (*fp) {
        if (fp[0] == '%' && fp[1] == 'N') { safe[sp++] = '\001'; fp += 2; }
        else if (strncmp(fp, "@TZ@", 4) == 0) { safe[sp++] = '\002'; fp += 4; }
        else safe[sp++] = *fp++;
    }
    safe[sp] = '\0';
    snprintf(ns9, sizeof ns9, "%09ld", out_nsec);
    z[0] = '\0';
    strftime(z, sizeof z, "%z", tm);
    if (strlen(z) == 5) snprintf(zc, sizeof zc, "%.3s:%.2s", z, z + 3);
    else snprintf(zc, sizeof zc, "%s", z);
    if (guard < cap) guard = cap;
    for (;;) {
        char *buf = cu_xmalloc(cap);
        size_t n = strftime(buf, cap, safe, tm);
        if (n > 0 || safe[0] == '\0') {
            const char *p = buf;
            while (*p) {
                if (*p == '\001') { fputs(ns9, stdout); p++; }
                else if (*p == '\002') { fputs(zc, stdout); p++; }
                else putchar((unsigned char)*p++);
            }
            putchar('\n');
            free(buf);
            free(safe);
            return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : -1;
        }
        free(buf);
        if (cap > guard) {
            /* strftime() returned 0 for a format that yields no text. */
            putchar('\n');
            free(safe);
            return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : -1;
        }
        if (cap > SIZE_MAX / 2) { errno = ENOMEM; free(safe); return -1; }
        cap *= 2;
    }
}

int main(int argc, char **argv)
{
    int opt, utc = 0;
    const char *operand = NULL, *date_str = NULL, *optfmt = NULL;
    const char *ref_file = NULL, *date_file = NULL, *set_str = NULL;
    int resolution = 0;
    time_t now;
    struct tm *tm;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    while ((opt = getopt(argc, argv, "ud:RI::J:r:f:s:N")) != -1) {
        switch (opt) {
        case 'u': utc = 1; break;
        case 'd': date_str = optarg; break;
        case 'r': ref_file = optarg; break;
        case 'f': date_file = optarg; break;
        case 's': set_str = optarg; break;
        case 'N': resolution = 1; break;
        case 'R': optfmt = "%a, %d %b %Y %H:%M:%S %z"; break;
        case 'I':
            if (!optarg || strcmp(optarg, "date") == 0) optfmt = "%Y-%m-%d";
            else if (strcmp(optarg, "hours") == 0) optfmt = "%Y-%m-%dT%H@TZ@";
            else if (strcmp(optarg, "minutes") == 0) optfmt = "%Y-%m-%dT%H:%M@TZ@";
            else if (strcmp(optarg, "seconds") == 0 || strcmp(optarg, "s") == 0) optfmt = "%Y-%m-%dT%H:%M:%S@TZ@";
            else if (strcmp(optarg, "ns") == 0) optfmt = "%Y-%m-%dT%H:%M:%S,%N@TZ@";
            else { cu_error(0, 0, "invalid argument '%s' for '--iso-8601'", optarg); return 2; }
            break;
        case 'J':
            if (strcmp(optarg, "date") == 0) optfmt = "%Y-%m-%d";
            else if (strcmp(optarg, "seconds") == 0) optfmt = "%Y-%m-%d %H:%M:%S@TZ@";
            else if (strcmp(optarg, "ns") == 0) optfmt = "%Y-%m-%d %H:%M:%S.%N@TZ@";
            else { cu_error(0, 0, "invalid argument '%s' for '--rfc-3339'", optarg); return 2; }
            break;
        default: return 2;
        }
    }
    if (utc) {
        setenv("TZ", "UTC0", 1);
        tzset();
    }
    if (resolution) {
        struct timespec res;
        if (clock_getres(CLOCK_REALTIME, &res) != 0) {
            cu_error(1, errno, "cannot get resolution");
            return 1;
        }
        printf("%lld.%09ld\n", (long long)res.tv_sec, res.tv_nsec);
        return 0;
    }
    if (set_str) {
        time_t t;
        int rc;
        if (parse_date_expr(set_str, &t) != 0 && parse_setdate(set_str, &t) != 0) {
            cu_error(0, 0, "invalid date '%s'", set_str);
            return 1;
        }
        {
            struct timespec ts;
            ts.tv_sec = t;
            ts.tv_nsec = 0;
            rc = clock_settime(CLOCK_REALTIME, &ts);
            if (rc != 0) cu_error(0, errno, "cannot set date");
        }
        if (operand && operand[0] != '+') {
            cu_error(2, 0, "extra operand '%s'", operand);
            return 2;
        }
        out_nsec = 0;
        tm = localtime(&t);
        if (!tm) { cu_error(1, 0, "time conversion failed"); return 1; }
        if (print_format(operand ? operand + 1 : (optfmt ? optfmt : "%a %b %e %H:%M:%S %Z %Y"), tm) != 0) {
            cu_error(0, errno, "write error");
            return 1;
        }
        return rc == 0 ? 0 : 1;
    }
    if (argc - optind > 1) {
        cu_error(2, 0, "usage: date [-u] [+format] | date [-u] mmddhhmm[[cc]yy][.ss]");
        return 2;
    }
    if (optind < argc) operand = argv[optind];
    {
        struct timespec rt;
        if (clock_gettime(CLOCK_REALTIME, &rt) == 0) out_nsec = rt.tv_nsec;
    }
    if (ref_file) {
        struct stat st;
        if (stat(ref_file, &st) != 0) {
            cu_error(1, errno, "%s", ref_file);
            return 1;
        }
        if (operand && operand[0] != '+') {
            cu_error(2, 0, "extra operand '%s'", operand);
            return 2;
        }
        out_nsec = CU_ST_MTIM(&st).tv_nsec;
        tm = localtime(&CU_ST_MTIM(&st).tv_sec);
        if (!tm) { cu_error(1, 0, "time conversion failed"); return 1; }
        if (print_format(operand ? operand + 1 : (optfmt ? optfmt : "%a %b %e %H:%M:%S %Z %Y"), tm) != 0) {
            cu_error(0, errno, "write error");
            return 1;
        }
        return 0;
    }
    if (date_file) {
        FILE *fp = strcmp(date_file, "-") == 0 ? stdin : fopen(date_file, "r");
        char *line = NULL;
        size_t cap = 0;
        ssize_t len;
        int status = 0;
        if (!fp) { cu_error(1, errno, "%s", date_file); return 1; }
        if (operand && operand[0] != '+') {
            cu_error(2, 0, "extra operand '%s'", operand);
            fclose(fp);
            return 2;
        }
        while ((len = getline(&line, &cap, fp)) >= 0) {
            char *p = line;
            time_t t;
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
            while (*p == ' ' || *p == '\t') p++;
            if (!*p) continue;
            out_nsec = 0;
            if (parse_date_expr(p, &t) != 0) {
                cu_error(0, 0, "invalid date '%s'", p);
                status = 1;
                continue;
            }
            tm = localtime(&t);
            if (!tm) { cu_error(0, 0, "time conversion failed"); status = 1; continue; }
            if (print_format(operand ? operand + 1 : (optfmt ? optfmt : "%a %b %e %H:%M:%S %Z %Y"), tm) != 0) {
                cu_error(0, errno, "write error");
                status = 1;
                break;
            }
        }
        free(line);
        if (fp != stdin) fclose(fp);
        return status;
    }
    if (date_str) {
        time_t t;
        out_nsec = 0;
        if (parse_date_expr(date_str, &t) != 0) {
            cu_error(0, 0, "invalid date '%s'", date_str);
            return 1;
        }
        if (operand && operand[0] != '+') {
            cu_error(2, 0, "extra operand '%s'", operand);
            return 2;
        }
        tm = localtime(&t);
        if (!tm) { cu_error(1, 0, "time conversion failed"); return 1; }
        if (print_format(operand ? operand + 1 : (optfmt ? optfmt : "%a %b %e %H:%M:%S %Z %Y"), tm) != 0) {
            cu_error(0, errno, "write error");
            return 1;
        }
        return 0;
    }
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
        if (print_format(optfmt ? optfmt : "%a %b %e %H:%M:%S %Z %Y", tm) != 0) {
            cu_error(0, errno, "write error");
            return 1;
        }
    }
    return 0;
}
