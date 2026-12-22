#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(int argc, char **argv)
{
    int i = 1;
    struct timespec total = { 0, 0 };

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) i = 2;
    if (i >= argc) {
        cu_error(2, 0, "usage: sleep time...");
        return 2;
    }
    for (; i < argc; i++) {
        char *end;
        long double v;
        long double secs;
        long long whole;

        errno = 0;
        v = strtold(argv[i], &end);
        if (errno || end == argv[i] || *end != '\0' || !(v >= 0) || v > 1e15L) {
            cu_error(0, 0, "invalid time interval '%s'", argv[i]);
            return 1;
        }
        secs = v;
        whole = (long long)secs;
        if (secs > 1e15L) {
            cu_error(0, 0, "invalid time interval '%s'", argv[i]);
            return 1;
        }
        if ((long double)total.tv_sec + secs > 9.0e18L) {
            cu_error(0, 0, "time interval overflow");
            return 1;
        }
        total.tv_sec += (time_t)whole;
        total.tv_nsec += (long)((secs - (long double)whole) * 1000000000.0L);
        if (total.tv_nsec >= 1000000000L) {
            total.tv_sec++;
            total.tv_nsec -= 1000000000L;
        }
    }
    while (nanosleep(&total, &total) != 0) {
        if (errno != EINTR) {
            cu_error(0, errno, "nanosleep");
            return 1;
        }
    }
    return 0;
}
