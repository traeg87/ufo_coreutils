#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int opt, wrap = 0, status = 0, i;
    const char *sep = "\n", *fmt = NULL;
    const char *ops[3];
    int nops = 0;
    long double first = 1.0L, incr = 1.0L, last = 1.0L;
    int all_int = 1;
    int decimals = 0, has_exp = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "f:s:w")) != -1) {
        switch (opt) {
        case 'f': fmt = optarg; break;
        case 's': sep = optarg; break;
        case 'w': wrap = 1; break;
        default: return 2;
        }
    }
    nops = argc - optind;
    if (nops < 1 || nops > 3) {
        cu_error(2, 0, "usage: seq [-w] [-f format] [-s string] [first [increment]] last");
        return 2;
    }
    for (i = 0; i < nops; i++) ops[i] = argv[optind + i];
    if (nops == 1) ops[2] = ops[0], ops[0] = "1", ops[1] = "1";
    else if (nops == 2) { ops[2] = ops[1]; ops[1] = "1"; }
    for (i = 0; i < 3; i++) {
        const char *s = ops[i], *p = s;
        if (*p == '+' || *p == '-') p++;
        if (!*p) { cu_error(2, 0, "invalid floating point argument: '%s'", s); return 2; }
        for (; *p; p++) {
            if (!isdigit((unsigned char)*p)) { all_int = 0; break; }
        }
        if (!all_int) {
            const char *q = s;
            if (*q == '+' || *q == '-') q++;
            while (isdigit((unsigned char)*q)) q++;
            if (*q == '.') {
                int d = 0;
                q++;
                while (isdigit((unsigned char)*q)) { q++; d++; }
                if (d > decimals) decimals = d;
            }
            if (*q == 'e' || *q == 'E') has_exp = 1;
        }
    }
    {
        long double vals[3];
        char *ends[3];
        for (i = 0; i < 3; i++) {
            errno = 0;
            vals[i] = strtold(ops[i], &ends[i]);
            if (errno || *ends[i] || !(vals[i] == vals[i])) {
                cu_error(2, 0, "invalid floating point argument: '%s'", ops[i]);
                return 2;
            }
        }
        first = vals[0]; incr = vals[1]; last = vals[2];
    }
    if (incr == 0) {
        cu_error(0, 0, "invalid Zero increment value: '0'");
        return 1;
    }
    if (all_int) {
        long long f = (long long)first, d = (long long)incr, l = (long long)last;
        char fbuf[512], lbuf[512];
        int width = 0;
        long long x;
        int firstout = 1;
        if (fmt) snprintf(fbuf, sizeof fbuf, fmt, (double)f);
        else snprintf(fbuf, sizeof fbuf, "%lld", f);
        if (fmt) snprintf(lbuf, sizeof lbuf, fmt, (double)l);
        else snprintf(lbuf, sizeof lbuf, "%lld", l);
        if (wrap) {
            width = (int)strlen(fbuf);
            if ((int)strlen(lbuf) > width) width = (int)strlen(lbuf);
        }
        if ((d > 0 && f > l) || (d < 0 && f < l)) {
            if (fflush(stdout) != 0 || ferror(stdout)) return 1;
            return 0;
        }
        for (x = f;; x += d) {
            char out[512], padded[512];
            if (!firstout && fputs(sep, stdout) == EOF) status = 1;
            if (fmt) snprintf(out, sizeof out, fmt, (double)x);
            else snprintf(out, sizeof out, "%lld", x);
            if (wrap && width > (int)strlen(out)) {
                int zeros = width - (int)strlen(out);
                size_t k = 0, pi = 0;
                if (out[0] == '-' || out[0] == '+') padded[k++] = out[pi++];
                while (zeros-- > 0) padded[k++] = '0';
                while (out[pi]) padded[k++] = out[pi++];
                padded[k] = '\0';
                fputs(padded, stdout);
            } else {
                fputs(out, stdout);
            }
            firstout = 0;
            if (d > 0 && x > l - d) break;
            if (d < 0 && x < l - d) break;
        }
        if (status == 0) {
            if (putchar('\n') == EOF) status = 1;
        }
        if (fflush(stdout) != 0 || ferror(stdout)) {
            cu_error(0, errno, "write error");
            status = 1;
        }
        return status;
    } else {
        long double x;
        char fmtbuf[128], fbuf[512], lbuf[512];
        int width = 0, firstout = 1;
        int user_fmt = (fmt != NULL);
        long double count;
        long long k, n;
        if (!fmt) {
            if (has_exp) snprintf(fmtbuf, sizeof fmtbuf, "%%Lg");
            else snprintf(fmtbuf, sizeof fmtbuf, "%%.%dLf", decimals);
            fmt = fmtbuf;
        }
        if (wrap) {
            if (user_fmt) snprintf(fbuf, sizeof fbuf, fmt, (double)first);
            else snprintf(fbuf, sizeof fbuf, fmt, first);
            if (user_fmt) snprintf(lbuf, sizeof lbuf, fmt, (double)last);
            else snprintf(lbuf, sizeof lbuf, fmt, last);
            width = (int)strlen(fbuf);
            if ((int)strlen(lbuf) > width) width = (int)strlen(lbuf);
        }
        if ((incr > 0 && first > last) || (incr < 0 && first < last)) {
            if (fflush(stdout) != 0 || ferror(stdout)) return 1;
            return 0;
        }
        count = (last - first) / incr;
        if (count < 0) count = 0;
        if (count > 1e9L) count = 1e9L;
        n = (long long)(count + 1e-12L) + 1;
        for (k = 0; k < n; k++) {
            char out[512];
            x = first + (long double)k * incr;
            if (user_fmt) snprintf(out, sizeof out, fmt, (double)x);
            else snprintf(out, sizeof out, fmt, x);
            if (wrap && width > (int)strlen(out)) {
                char padded[512];
                int zeros = width - (int)strlen(out);
                size_t z = 0, pi = 0;
                if (out[0] == '-' || out[0] == '+') padded[z++] = out[pi++];
                while (zeros-- > 0) padded[z++] = '0';
                while (out[pi]) padded[z++] = out[pi++];
                padded[z] = '\0';
                snprintf(out, sizeof out, "%s", padded);
            }
            if (!firstout && fputs(sep, stdout) == EOF) status = 1;
            if (fputs(out, stdout) == EOF) status = 1;
            firstout = 0;
        }
        if (status == 0 && putchar('\n') == EOF) status = 1;
        if (fflush(stdout) != 0 || ferror(stdout)) {
            cu_error(0, errno, "write error");
            status = 1;
        }
        return status;
    }
}
