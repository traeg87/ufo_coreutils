#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int follow_flag, reverse_flag, byte_mode, plus_mode;
static int quiet_flag, retry_flag, verbose_flag;
static int pid_opt = 0;
static char line_delim = '\n';
static double sleep_sec = 0.2;
static long long amount = 10;
static int status = 0;

static void sleep_ms(long ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int pid_alive(void)
{
    if (pid_opt <= 0) return 1;
    if (kill(pid_opt, 0) == 0) return 1;
    return errno != ESRCH;
}

static int emit(const void *buf, size_t len)
{
    if (len == 0) return 0;
    if (cu_write_all(STDOUT_FILENO, buf, len) < 0) {
        cu_error(0, errno, "write error");
        status = 1;
        return -1;
    }
    return 0;
}

static int copy_fd(int fd)
{
    char buf[65536];
    for (;;) {
        ssize_t n = read(fd, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            status = 1;
            return -1;
        }
        if (n == 0) break;
        if (emit(buf, (size_t)n) != 0) return -1;
    }
    return 0;
}

/* Find start offset for line mode on a regular file. */
static off_t line_start(int fd, off_t size, long long n, int plus, int *found)
{
    *found = 1;
    if (plus) {
        char buf[65536];
        off_t pos = 0;
        long long seen = 0;
        if (n <= 1) return 0;
        while (pos < size) {
            ssize_t r = pread(fd, buf, sizeof buf, pos);
            ssize_t k;
            if (r <= 0) break;
            for (k = 0; k < r; k++) {
                if (buf[k] == line_delim) {
                    seen++;
                    if (seen == n - 1) return pos + k + 1;
                }
            }
            pos += r;
        }
        *found = 0;
        return size;
    }
    {
        long long want = (n >= LLONG_MAX - 1) ? LLONG_MAX : n + 1;
        long long seen = 0;
        off_t pos = size;
        char buf[65536];
        char lastc;
        if (n <= 0) return size;
        if (size > 0 && pread(fd, &lastc, 1, size - 1) == 1 && lastc != line_delim)
            want = n;
        while (pos > 0) {
            size_t chunk = (size_t)(pos > (off_t)sizeof buf ? (off_t)sizeof buf : pos);
            ssize_t r, k;
            pos -= (off_t)chunk;
            r = pread(fd, buf, chunk, pos);
            if (r <= 0) break;
            for (k = r - 1; k >= 0; k--) {
                if (buf[k] == line_delim) {
                    seen++;
                    if (seen == want) return pos + k + 1;
                }
            }
        }
        return 0;
    }
}

static int follow_regular(int fd, off_t cur)
{
    for (;;) {
        struct stat st;
        if (!pid_alive()) return 0;
        sleep_ms((long)(sleep_sec * 1000.0));
        if (!pid_alive()) return 0;
        if (fstat(fd, &st) != 0) { cu_error(0, errno, "fstat"); status = 1; return -1; }
        if (st.st_size < cur) {
            cur = 0;
        }
        if (st.st_size > cur) {
            off_t after;
            if (lseek(fd, cur, SEEK_SET) < 0) break;
            if (copy_fd(fd) != 0) return -1;
            after = lseek(fd, 0, SEEK_CUR);
            cur = after >= 0 ? after : st.st_size;
        }
        if (st.st_size < cur) cur = 0;
    }
    return 0;
}

/* Read all lines for -r mode. */
static int reverse_output(int fd)
{
    FILE *fp = fdopen(dup(fd), "r");
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    char **lines = NULL;
    size_t n = 0, c = 0;
    size_t i, start;
    if (!fp) { cu_error(0, errno, "fdopen"); return 1; }
    while ((len = getdelim(&line, &cap, line_delim, fp)) >= 0) {
        size_t blen = (size_t)len;
        if (blen > 0 && line[blen - 1] == line_delim) blen--;
        if (n == c) { c = c ? c * 2 : 256; lines = cu_xrealloc(lines, c * sizeof *lines); }
        lines[n] = cu_xmalloc(blen + 2);
        memcpy(lines[n], line, blen);
        lines[n][blen] = line_delim;
        lines[n][blen + 1] = '\0';
        n++;
    }
    free(line);
    fclose(fp);
    if (plus_mode) {
        unsigned long long ua = amount > 0 ? (unsigned long long)amount - 1 : 0;
        start = ua > (unsigned long long)n ? n : (size_t)ua;
    } else {
        unsigned long long ua = amount > 0 ? (unsigned long long)amount : 0;
        start = ua >= (unsigned long long)n ? 0 : n - (size_t)ua;
    }
    for (i = n; i > start; i--) fputs(lines[i - 1], stdout);
    for (i = 0; i < n; i++) free(lines[i]);
    free(lines);
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); return 1; }
    return 0;
}

/* Non-regular stream handling (pipes, FIFOs, and stdin). */
struct ring {
    char **v;
    size_t *lens;
    size_t cap, limit, total;
};

static int ring_store(struct ring *r, const char *data, size_t len)
{
    size_t slot;
    if (r->limit == 0) return 0;
    if (r->cap < r->limit && r->total == r->cap) {
        size_t ncap = r->cap ? r->cap * 2 : 16;
        if (ncap > r->limit || ncap < r->cap) ncap = r->limit;
        r->v = cu_xrealloc(r->v, ncap * sizeof *r->v);
        r->lens = cu_xrealloc(r->lens, ncap * sizeof *r->lens);
        memset(r->v + r->cap, 0, (ncap - r->cap) * sizeof *r->v);
        memset(r->lens + r->cap, 0, (ncap - r->cap) * sizeof *r->lens);
        r->cap = ncap;
    }
    if (r->cap == 0) return 0;
    slot = r->total % r->cap;
    free(r->v[slot]);
    r->v[slot] = cu_xmalloc(len + 1);
    memcpy(r->v[slot], data, len);
    r->v[slot][len] = '\0';
    r->lens[slot] = len;
    r->total++;
    return 0;
}

static void ring_flush(struct ring *r)
{
    size_t count = r->total < r->cap ? r->total : r->cap;
    size_t start = (r->total >= r->cap && r->cap > 0) ? (r->total % r->cap) : 0;
    size_t k;
    for (k = 0; k < count; k++) {
        size_t slot = (start + k) % r->cap;
        emit(r->v[slot], r->lens[slot]);
    }
    for (k = 0; k < r->cap; k++) { free(r->v[k]); r->v[k] = NULL; r->lens[k] = 0; }
    r->total = 0;
}

static int stream_lines(int fd)
{
    struct ring ring;
    char buf[65536];
    char *lb = NULL;
    size_t llen = 0, lcap = 0;
    long long skipped = 0;
    int initial = 1;
    (void)initial;

    memset(&ring, 0, sizeof ring);
    if (!plus_mode && !reverse_flag && amount > 0) {
        unsigned long long ua = (unsigned long long)amount;
        ring.limit = ua > (unsigned long long)SIZE_MAX ? SIZE_MAX : (size_t)ua;
    }
    for (;;) {
        ssize_t n = read(fd, buf, sizeof buf);
        ssize_t i;
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            status = 1;
            break;
        }
        if (n == 0) {
            if (llen > 0) {
                if (plus_mode) {
                    if (skipped >= amount - 1) emit(lb, llen);
                } else if (follow_flag && !initial) {
                    emit(lb, llen);
                } else {
                    ring_store(&ring, lb, llen);
                }
                llen = 0;
            }
            if (!plus_mode && (follow_flag ? initial : 1)) {
                ring_flush(&ring);
            }
            break;
        }
        for (i = 0; i < n; i++) {
            char c = buf[i];
            if (llen + 1 > lcap) {
                lcap = lcap ? lcap * 2 : 256;
                lb = cu_xrealloc(lb, lcap);
            }
            lb[llen++] = c;
            if (c == line_delim) {
                if (plus_mode) {
                    if (skipped < amount - 1) skipped++;
                    else emit(lb, llen);
                } else if (follow_flag && !initial) {
                    emit(lb, llen);
                } else {
                    ring_store(&ring, lb, llen);
                }
                llen = 0;
            }
        }
    }
    free(lb);
    if (ring.v) {
        size_t k;
        for (k = 0; k < ring.cap; k++) free(ring.v[k]);
        free(ring.v);
        free(ring.lens);
    }
    return status;
}

static int stream_bytes(int fd)
{
    char buf[65536];
    unsigned long long skip_left = plus_mode ? (amount > 0 ? (unsigned long long)(amount - 1) : 0) : 0;
    size_t keep = 0;
    if (!plus_mode && amount > 0) {
        unsigned long long ua = (unsigned long long)amount;
        keep = ua > (unsigned long long)SIZE_MAX ? SIZE_MAX : (size_t)ua;
    }
    char *q = NULL;
    size_t qlen = 0, qcap = 0;
    int initial = 1;
    (void)initial;

    for (;;) {
        ssize_t n = read(fd, buf, sizeof buf);
        ssize_t i;
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "read error");
            status = 1;
            break;
        }
        if (n == 0) {
            if (!plus_mode && (follow_flag ? initial : 1)) {
                if (qlen) emit(q, qlen);
                qlen = 0;
            }
            break;
        }
        i = 0;
        if (skip_left > 0) {
            unsigned long long take = (unsigned long long)n < skip_left ? (unsigned long long)n : skip_left;
            i = (ssize_t)take;
            skip_left -= take;
        }
        if (i >= n) continue;
        if (plus_mode || (follow_flag && !initial)) {
            emit(buf + i, (size_t)(n - i));
        } else if (keep == 0) {
            /* last 0 bytes: nothing */
        } else {
            size_t add = (size_t)(n - i);
            if (qlen + add > qcap) {
                qcap = qlen + add;
                q = cu_xrealloc(q, qcap);
            }
            memcpy(q + qlen, buf + i, add);
            qlen += add;
            if (qlen > keep) {
                size_t out = qlen - keep;
                emit(q, out);
                memmove(q, q + out, keep);
                qlen = keep;
            }
        }
    }
    free(q);
    return status;
}

int main(int argc, char **argv)
{
    int opt, is_regular = 0;
    int fd;
    const char *path = NULL;
    struct stat st;
    off_t size = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "fn:c:rzqP:Rs:v")) != -1) {
        switch (opt) {
        case 'f': follow_flag = 1; break;
        case 'r': reverse_flag = 1; break;
        case 'z': line_delim = '\0'; break;
        case 'q': quiet_flag = 1; break;
        case 'v': verbose_flag = 1; break;
        case 'R': retry_flag = 1; break;
        case 'P': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v <= 0) {
                cu_error(2, 0, "invalid PID '%s'", optarg);
                return 2;
            }
            pid_opt = (int)v;
            break;
        }
        case 's': {
            char *end;
            errno = 0;
            sleep_sec = strtod(optarg, &end);
            if (errno || end == optarg || *end != '\0' || sleep_sec <= 0) {
                cu_error(2, 0, "invalid number '%s'", optarg);
                return 2;
            }
            break;
        }
        case 'n':
        case 'c': {
            const char *a = optarg;
            long long v;
            int k = 0;
            if (*a == '+') { k = 1; a++; }
            else if (*a == '-') { a++; }
            if (cu_parse_ll(a, &v) != 0 || v < 0) {
                cu_error(2, 0, "invalid number '%s'", optarg);
                return 2;
            }
            amount = v;
            plus_mode = k;
            byte_mode = (opt == 'c');
            break;
        }
        default: return 2;
        }
    }
    if (argc - optind > 1) {
        cu_error(2, 0, "usage: tail [-f] [-c number|-n number] [-r] [file]");
        return 2;
    }
    if (reverse_flag && byte_mode) {
        cu_error(2, 0, "-r cannot be used with -c");
        return 2;
    }
    if (optind < argc) path = argv[optind];
    if (path && strcmp(path, "-") != 0) {
        for (;;) {
            fd = open(path, O_RDONLY);
            if (fd >= 0) break;
            if (follow_flag && retry_flag && errno == ENOENT) {
                cu_error(0, errno, "cannot open '%s' for reading", path);
                sleep_ms((long)(sleep_sec * 1000.0));
                continue;
            }
            cu_error(1, errno, "%s", path);
            return 1;
        }
    } else {
        fd = STDIN_FILENO;
    }
    if (verbose_flag && !quiet_flag && path && strcmp(path, "-") != 0) {
        printf("==> %s <==\n", path);
        fflush(stdout);
    }
    (void)quiet_flag;
    if (fstat(fd, &st) == 0) {
        is_regular = S_ISREG(st.st_mode);
        size = st.st_size;
    }
    if (reverse_flag) {
        int rc = reverse_output(fd);
        if (fd != STDIN_FILENO) close(fd);
        return rc;
    }
    if (is_regular) {
        off_t start;
        if (byte_mode) {
            if (plus_mode) {
                unsigned long long off = amount > 0 ? (unsigned long long)(amount - 1) : 0;
                start = off > (unsigned long long)size ? size : (off_t)off;
            } else {
                start = (unsigned long long)amount < (unsigned long long)size
                            ? size - (off_t)amount : 0;
            }
        } else {
            int found = 1;
            start = line_start(fd, size, amount, plus_mode, &found);
        }
        if (lseek(fd, start, SEEK_SET) < 0) {
            cu_error(0, errno, "%s", path ? path : "standard input");
            if (fd != STDIN_FILENO) close(fd);
            return 1;
        }
        copy_fd(fd);
        if (follow_flag && status == 0 && pid_alive()) {
            off_t cur = lseek(fd, 0, SEEK_CUR);
            follow_regular(fd, cur);
        }
    } else {
        if (byte_mode) stream_bytes(fd);
        else stream_lines(fd);
    }
    if (fd != STDIN_FILENO) close(fd);
    return status;
}
