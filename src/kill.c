#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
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

static void list_signal_table(void)
{
    int sig;
    for (sig = 1; sig < 128; sig++) {
        const char *name = cu_signal_name(sig);
        if (!name) continue;
        printf("%2d %s\n", sig, name);
    }
}

static int list_value(const char *arg)
{
    long long v;
    if (arg[0] == '0' && (arg[1] == 'x' || arg[1] == 'X')) {
        char *end;
        unsigned long long mask;
        errno = 0;
        mask = strtoull(arg + 2, &end, 16);
        if (errno || end == arg + 2 || *end != '\0') {
            cu_error(0, 0, "invalid signal mask '%s'", arg);
            return 1;
        }
        {
            int sig, first = 1;
            for (sig = 1; sig < 64; sig++) {
                if (mask & (1ULL << (sig - 1))) {
                    const char *name = cu_signal_name(sig);
                    if (!name) continue;
                    if (!first) putchar(' ');
                    fputs(name, stdout);
                    first = 0;
                }
            }
            putchar('\n');
        }
        return 0;
    }
    if (arg[0] >= '0' && arg[0] <= '9') {
        if (cu_parse_ll(arg, &v) != 0 || v < 0 || v > 255) {
            cu_error(0, 0, "invalid signal number '%s'", arg);
            return 1;
        }
        {
            long long sv = v >= 128 ? v - 128 : v;
            const char *name = cu_signal_name((int)sv);
            if (!name && sv == 0) name = "0";
            if (!name) {
                cu_error(0, 0, "invalid signal number '%s'", arg);
                return 1;
            }
            printf("%s\n", name);
        }
    } else {
        int sig = lookup_signal(arg);
        if (sig < 0) {
            cu_error(0, 0, "invalid signal '%s'", arg);
            return 1;
        }
        printf("%d\n", sig);
    }
    return 0;
}

static int has_handler(pid_t pid, int sig)
{
    char path[64], line[512];
    FILE *fp;
    unsigned long long mask = 0;
    snprintf(path, sizeof path, "/proc/%ld/status", (long)pid);
    fp = fopen(path, "r");
    if (!fp) return 1;
    while (fgets(line, sizeof line, fp)) {
        if (strncmp(line, "SigCgt:", 7) == 0) {
            mask = strtoull(line + 7, NULL, 16);
            break;
        }
    }
    fclose(fp);
    if (sig <= 0 || sig > 63) return 1;
    return (mask & (1ULL << (sig - 1))) != 0;
}

static void show_state(pid_t pid)
{
    char path[64], line[512];
    FILE *fp;
    snprintf(path, sizeof path, "/proc/%ld/status", (long)pid);
    fp = fopen(path, "r");
    if (!fp) {
        cu_error(0, errno, "%s", path);
        return;
    }
    while (fgets(line, sizeof line, fp)) {
        if (strncmp(line, "Name:", 5) == 0 || strncmp(line, "State:", 6) == 0 ||
            strncmp(line, "Sig", 3) == 0 || strncmp(line, "ShdPnd:", 7) == 0)
            fputs(line, stdout);
    }
    fclose(fp);
}

int main(int argc, char **argv)
{
    int i = 1, sig = SIGTERM, status = 0;
    int all_flag = 0, pid_flag = 0, verbose_flag = 0, require_handler = 0;
    int queue_flag = 0, timeout_ms = -1, follow_sig = SIGKILL;
    long long queue_val = 0;
    pid_t sent_pids[1024];
    int nsent = 0;
    int posix;

    cu_init(argv[0]);
    posix = strcmp(cu_profile_name(), "posix") == 0;
    if (argc < 2) {
        cu_error(2, 0, "usage: kill [-s signal_name] pid... | kill -l [exit_status]");
        return 2;
    }
    while (i < argc) {
        const char *a = argv[i];
        if (strcmp(a, "--") == 0) { i++; break; }
        if (!posix && a[0] == '-' && a[1] == '-' && a[2] != '\0') {
            const char *name = a + 2, *eq = strchr(name, '=');
            size_t nl = eq ? (size_t)(eq - name) : strlen(name);
            if (nl == 3 && strncmp(name, "all", 3) == 0) { all_flag = 1; i++; continue; }
            if (nl == 3 && strncmp(name, "pid", 3) == 0) { pid_flag = 1; i++; continue; }
            if (nl == 5 && strncmp(name, "table", 5) == 0) {
                list_signal_table();
                return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
            }
            if (nl == 4 && strncmp(name, "list", 4) == 0) {
                if (eq) return list_value(eq + 1);
                if (i + 1 < argc && argv[i + 1][0] != '-') {
                    int r = list_value(argv[i + 1]);
                    i += 2;
                    return r;
                }
                list_signals();
                return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
            }
            if (nl == 6 && strncmp(name, "signal", 6) == 0) {
                const char *val = eq ? eq + 1 : (i + 1 < argc ? argv[++i] : NULL);
                if (!val) { cu_error(2, 0, "option '--signal' requires an argument"); return 2; }
                sig = lookup_signal(val);
                if (sig < 0) { cu_error(2, 0, "invalid signal '%s'", val); return 2; }
                i++;
                continue;
            }
            if (nl == 5 && strncmp(name, "queue", 5) == 0) {
                const char *val = eq ? eq + 1 : (i + 1 < argc ? argv[++i] : NULL);
                if (!val) { cu_error(2, 0, "option '--queue' requires an argument"); return 2; }
                if (cu_parse_ll(val, &queue_val) != 0) { cu_error(2, 0, "invalid queue value '%s'", val); return 2; }
                queue_flag = 1;
                i++;
                continue;
            }
            if (nl == 7 && strncmp(name, "timeout", 7) == 0) {
                const char *val = eq ? eq + 1 : (i + 1 < argc ? argv[++i] : NULL);
                long long v;
                if (!val || cu_parse_ll(val, &v) != 0 || v < 0) { cu_error(2, 0, "invalid timeout"); return 2; }
                timeout_ms = (int)v;
                if (i + 1 >= argc) { cu_error(2, 0, "option '--timeout' requires a follow-up signal"); return 2; }
                follow_sig = lookup_signal(argv[++i]);
                if (follow_sig < 0) { cu_error(2, 0, "invalid signal '%s'", argv[i]); return 2; }
                i++;
                continue;
            }
            if (nl == 7 && strncmp(name, "verbose", 7) == 0) { verbose_flag = 1; i++; continue; }
            if (nl == 15 && strncmp(name, "require-handler", 15) == 0) { require_handler = 1; i++; continue; }
            if (nl == 18 && strncmp(name, "show-process-state", 18) == 0) {
                const char *val = eq ? eq + 1 : (i + 1 < argc ? argv[++i] : NULL);
                long long v;
                if (!val || cu_parse_ll(val, &v) != 0) { cu_error(2, 0, "invalid process id"); return 2; }
                show_state((pid_t)v);
                return 0;
            }
            cu_error(2, 0, "unrecognized option '%s'", a);
            return 2;
        }
        if (strcmp(a, "-l") == 0) {
            if (argc - i == 1) {
                list_signals();
                return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
            }
            if (argc - i == 2) return list_value(argv[i + 1]);
            {
                long long v;
                if (cu_parse_ll(argv[i + 1], &v) != 0 || v < 0 || v > 255) {
                    cu_error(0, 0, "invalid exit status '%s'", argv[i + 1]);
                    return 1;
                }
                return list_value(argv[i + 1]);
            }
        }
        if (a[0] == '-' && a[1] != '\0') {
            if (strcmp(a, "-s") == 0) {
                if (i + 1 >= argc) { cu_error(2, 0, "option -s needs a signal name"); return 2; }
                sig = lookup_signal(argv[++i]);
                if (sig < 0) { cu_error(2, 0, "invalid signal '%s'", argv[i]); return 2; }
                i++;
                continue;
            }
            if (!posix && strcmp(a, "-L") == 0) { list_signal_table(); return 0; }
            if (!posix && strcmp(a, "-a") == 0) { all_flag = 1; i++; continue; }
            if (!posix && strcmp(a, "-p") == 0) { pid_flag = 1; i++; continue; }
            if (!posix && strcmp(a, "-r") == 0) { require_handler = 1; i++; continue; }
            if (!posix && strcmp(a, "-v") == 0) { verbose_flag = 1; i++; continue; }
            if (!posix && strcmp(a, "-q") == 0) {
                if (i + 1 >= argc || cu_parse_ll(argv[++i], &queue_val) != 0) {
                    cu_error(2, 0, "invalid queue value"); return 2;
                }
                queue_flag = 1;
                i++;
                continue;
            }
            /* -SIGNAL form */
            sig = lookup_signal(a + 1);
            if (sig < 0) { cu_error(2, 0, "invalid signal '%s'", a + 1); return 2; }
            i++;
            break;
        }
        break;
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
        if (pid_flag) {
            printf("%ld\n", (long)pid);
            continue;
        }
        if (require_handler && !has_handler(pid, sig)) continue;
        if (verbose_flag)
            printf("sending signal %d to pid %ld\n", sig, (long)pid);
        if (queue_flag) {
            union sigval qv;
            qv.sival_int = (int)queue_val;
            if (sigqueue(pid, sig, qv) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
        } else if (kill(pid, sig) != 0) {
            cu_error(0, errno, "%s", argv[i]);
            status = 1;
        } else if (timeout_ms >= 0 && nsent < 1024) {
            sent_pids[nsent++] = pid;
        }
    }
    (void)all_flag;
    if (timeout_ms >= 0 && nsent > 0) {
        int elapsed = 0;
        while (elapsed < timeout_ms) {
            int alive = 0, k;
            for (k = 0; k < nsent; k++)
                if (kill(sent_pids[k], 0) == 0) alive = 1;
            if (!alive) break;
            {
                struct timespec ts;
                ts.tv_sec = 0;
                ts.tv_nsec = 10000000L;
                nanosleep(&ts, NULL);
            }
            elapsed += 10;
        }
        {
            int k;
            for (k = 0; k < nsent; k++)
                if (kill(sent_pids[k], 0) == 0) kill(sent_pids[k], follow_sig);
        }
    }
    return status;
}
