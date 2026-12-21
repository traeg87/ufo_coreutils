#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int lookup_signal(const char *spec)
{
    size_t i;
    int all_digits = 1;
    if (!spec || !*spec) return -1;
    for (i = 0; spec[i]; i++)
        if (spec[i] < '0' || spec[i] > '9') { all_digits = 0; break; }
    if (all_digits) {
        long long v;
        if (cu_parse_ll(spec, &v) != 0 || v < 0 || v > INT_MAX) return -1;
        return (int)v;
    }
    return cu_signal_by_name(spec);
}

static void list_signals(void)
{
    int sig, first = 1;
    for (sig = 1; sig < 128; sig++) {
        const char *name = cu_signal_name(sig);
        if (!name) continue;
        if (!first) putchar(' ');
        fputs(name, stdout);
        first = 0;
    }
    putchar('\n');
}

int main(int argc, char **argv)
{
    int i = 1, sig = SIGTERM, status = 0;

    cu_init(argv[0]);
    if (argc < 2) {
        cu_error(2, 0, "usage: kill [-s signal_name] pid... | kill -l [exit_status]");
        return 2;
    }
    if (strcmp(argv[i], "-l") == 0) {
        if (argc - i == 1) {
            list_signals();
            return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
        }
        if (argc - i == 2) {
            long long v;
            if (cu_parse_ll(argv[i + 1], &v) != 0 || v < 0 || v > 255) {
                cu_error(0, 0, "invalid exit status '%s'", argv[i + 1]);
                return 1;
            }
            {
                long long sv = v >= 128 ? v - 128 : v;
                const char *name = cu_signal_name((int)sv);
                if (!name && sv == 0) name = "0";
                if (!name) {
                    cu_error(0, 0, "invalid signal number '%lld'", v);
                    return 1;
                }
                printf("%s\n", name);
                return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
            }
        }
        cu_error(2, 0, "usage: kill -l [exit_status]");
        return 2;
    }
    if (strcmp(argv[i], "--") == 0) {
        i++;
    } else if (strcmp(argv[i], "-s") == 0) {
        if (i + 1 >= argc) {
            cu_error(2, 0, "option -s needs a signal name");
            return 2;
        }
        sig = lookup_signal(argv[i + 1]);
        if (sig < 0) {
            cu_error(2, 0, "invalid signal '%s'", argv[i + 1]);
            return 2;
        }
        i += 2;
    } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
        sig = lookup_signal(argv[i] + 1);
        if (sig < 0) {
            cu_error(2, 0, "invalid signal '%s'", argv[i] + 1);
            return 2;
        }
        i++;
    }
    if (i >= argc) {
        cu_error(2, 0, "usage: kill [-s signal_name] pid...");
        return 2;
    }
    for (; i < argc; i++) {
        long long v;
        pid_t pid;
        if (cu_parse_ll(argv[i], &v) != 0 || v < INT_MIN || v > INT_MAX) {
            cu_error(0, 0, "invalid process id '%s'", argv[i]);
            status = 1;
            continue;
        }
        pid = (pid_t)v;
        if (kill(pid, sig) != 0) {
            cu_error(0, errno, "%s", argv[i]);
            status = 1;
        }
    }
    return status;
}
