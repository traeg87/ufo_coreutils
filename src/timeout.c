#include "cu.h"

#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t pending_sig = 0;

static void on_signal(int sig)
{
    if (!pending_sig) pending_sig = sig;
}

static int parse_duration(const char *s, struct timespec *out)
{
    char *end;
    long double v;
    long double mult = 1.0L;

    if (!s || !*s) return -1;
    errno = 0;
    v = strtold(s, &end);
    if (errno || end == s || !(v >= 0) || v > 1e15L) return -1;
    if (*end) {
        switch (*end) {
        case 's': mult = 1.0L; break;
        case 'm': mult = 60.0L; break;
        case 'h': mult = 3600.0L; break;
        case 'd': mult = 86400.0L; break;
        default: return -1;
        }
        end++;
        if (*end) return -1;
    }
    v *= mult;
    if (v > 1e15L) return -1;
    out->tv_sec = (time_t)v;
    out->tv_nsec = (long)((v - (long double)out->tv_sec) * 1000000000.0L);
    return 0;
}

static void ts_add(struct timespec *a, const struct timespec *b)
{
    a->tv_sec += b->tv_sec;
    a->tv_nsec += b->tv_nsec;
    if (a->tv_nsec >= 1000000000L) {
        a->tv_sec++;
        a->tv_nsec -= 1000000000L;
    }
}

static int ts_le(const struct timespec *a, const struct timespec *b)
{
    if (a->tv_sec != b->tv_sec) return a->tv_sec < b->tv_sec;
    return a->tv_nsec <= b->tv_nsec;
}

static void sleep_ms(long ms)
{
    struct timespec ts;
    if (ms <= 0) return;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {
        if (pending_sig) break;
    }
}

static void send_sig(pid_t pid, int sig, int only_child)
{
    if (only_child) kill(pid, sig);
    else kill(-pid, sig);
}

static const char *sig_label(int sig, char *buf, size_t cap)
{
    if (sig == SIGTERM) return "TERM";
    if (sig == SIGKILL) return "KILL";
    if (sig == SIGHUP) return "HUP";
    if (sig == SIGINT) return "INT";
    if (sig == SIGQUIT) return "QUIT";
    snprintf(buf, cap, "%d", sig);
    return buf;
}

int main(int argc, char **argv)
{
    int opt, only_child = 0, preserve = 0, sig = SIGTERM, verbose = 0;
    int have_kill = 0, status = 0, timed_out = 0;
    struct timespec dur = { 0, 0 }, kill_after = { 0, 0 };
    int idx;
    pid_t pid;
    int child_status = 0;
    struct timespec start, deadline = { 0, 0 }, kill_deadline = { 0, 0 };
    int sent_first = 0, sent_kill = 0;
    int child_done = 0;
    int term_sig = 0;
    struct sigaction sa;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "+fk:ps:v")) != -1) {
        switch (opt) {
        case 'f': only_child = 1; break;
        case 'v': verbose = 1; break;
        case 'k':
            if (parse_duration(optarg, &kill_after) != 0) {
                cu_error(2, 0, "invalid duration '%s'", optarg);
                return 2;
            }
            have_kill = 1;
            break;
        case 'p': preserve = 1; break;
        case 's':
            sig = cu_signal_by_name(optarg);
            if (sig < 0) {
                cu_error(2, 0, "invalid signal '%s'", optarg);
                return 2;
            }
            break;
        default: return 2;
        }
    }
    idx = optind;
    if (argc - idx < 2) {
        cu_error(2, 0, "usage: timeout [-fp] [-k time] [-s signal] duration utility [argument...]");
        return 2;
    }
    if (parse_duration(argv[idx], &dur) != 0) {
        cu_error(2, 0, "invalid duration '%s'", argv[idx]);
        return 2;
    }
    fflush(stdout);
    fflush(stderr);
    clock_gettime(CLOCK_MONOTONIC, &start);

    pid = fork();
    if (pid < 0) {
        cu_error(125, errno, "fork");
        return 125;
    }
    if (pid == 0) {
        if (!only_child) {
            setpgid(0, 0);
        }
        execvp(argv[idx + 1], &argv[idx + 1]);
        {
            int e = errno;
            fprintf(stderr, "%s: %s: %s\n", cu_prog, argv[idx + 1], strerror(e));
            _exit(e == ENOENT ? 127 : 126);
        }
    }
    if (!only_child) {
        /* Best effort: close the race before the child calls setpgid itself. */
        setpgid(pid, pid);
    }

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    sigaction(SIGQUIT, &sa, NULL);

    if (dur.tv_sec != 0 || dur.tv_nsec != 0) {
        deadline = start;
        ts_add(&deadline, &dur);
    }
    for (;;) {
        pid_t r = waitpid(pid, &child_status, WNOHANG);
        if (r == pid) {
            child_done = 1;
            break;
        }
        if (r < 0) {
            if (errno == EINTR) continue;
            cu_error(125, errno, "waitpid");
            return 125;
        }
        {
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            if (pending_sig) {
                int s = (int)pending_sig;
                pending_sig = 0;
                send_sig(pid, s, only_child);
                if (!sent_first) {
                    sent_first = 1;
                    send_sig(pid, SIGCONT, only_child);
                    if (have_kill) {
                        kill_deadline = now;
                        ts_add(&kill_deadline, &kill_after);
                    }
                }
            }
            if ((dur.tv_sec != 0 || dur.tv_nsec != 0) && !sent_first && ts_le(&deadline, &now)) {
                timed_out = 1;
                sent_first = 1;
                if (verbose) {
                    char sb[32];
                    fprintf(stderr, "%s: sending signal %s to command ‘%s’\n",
                            cu_prog, sig_label(sig, sb, sizeof sb), argv[idx + 1]);
                }
                send_sig(pid, sig, only_child);
                send_sig(pid, SIGCONT, only_child);
                if (have_kill) {
                    kill_deadline = now;
                    ts_add(&kill_deadline, &kill_after);
                }
            }
            if (sent_first && have_kill && !sent_kill && ts_le(&kill_deadline, &now)) {
                sent_kill = 1;
                if (verbose) {
                    char sb[32];
                    fprintf(stderr, "%s: sending signal %s to command ‘%s’\n",
                            cu_prog, sig_label(SIGKILL, sb, sizeof sb), argv[idx + 1]);
                }
                send_sig(pid, SIGKILL, only_child);
            }
        }
        sleep_ms(5);
    }
    if (!child_done) return 125;
    if (WIFEXITED(child_status)) {
        status = WEXITSTATUS(child_status);
    } else if (WIFSIGNALED(child_status)) {
        term_sig = WTERMSIG(child_status);
        status = 128 + term_sig;
    }
    if (timed_out && !preserve) {
        status = 124;
        term_sig = 0;
    }
    if (pending_sig) {
        int s = (int)pending_sig;
        signal(s, SIG_DFL);
        raise(s);
    }
    if (term_sig) {
        struct rlimit rl;
        if (getrlimit(RLIMIT_CORE, &rl) == 0) {
            rl.rlim_cur = 0;
            (void)setrlimit(RLIMIT_CORE, &rl);
        }
        signal(term_sig, SIG_DFL);
        raise(term_sig);
        _exit(128 + term_sig);
    }
    return status;
}
