#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int parse_size(const char *s, uint64_t *out)
{
    uint64_t v = 0;
    const unsigned char *p = (const unsigned char *)s;
    uint64_t mul = 1;
    if (*p == '\0') return -1;
    while (*p >= '0' && *p <= '9') {
        unsigned d = (unsigned)(*p - '0');
        if (v > (UINT64_MAX - d) / 10u) return -1;
        v = v * 10u + d;
        p++;
    }
    if (*p) {
        switch (*p) {
        case 'k': case 'K': mul = 1024ULL; break;
        case 'm': case 'M': mul = 1024ULL * 1024ULL; break;
        case 'g': case 'G': mul = 1024ULL * 1024ULL * 1024ULL; break;
        case 't': case 'T': mul = 1024ULL * 1024ULL * 1024ULL * 1024ULL; break;
        case 'p': case 'P': mul = 1024ULL * 1024ULL * 1024ULL * 1024ULL * 1024ULL; break;
        case 'e': case 'E': mul = 1024ULL * 1024ULL * 1024ULL * 1024ULL * 1024ULL * 1024ULL; break;
        default: return -1;
        }
        p++;
        if (*p == 'B' || *p == 'b') p++;
        if (*p) return -1;
        if (v > UINT64_MAX / mul) return -1;
        v *= mul;
    }
    *out = v;
    return 0;
}

static int fill_write(int fd, int zero, FILE *rnd, uint64_t len, int *ioerr)
{
    unsigned char buf[65536];
    uint64_t left = len;
    if (lseek(fd, 0, SEEK_SET) < 0 && errno != ESPIPE) {
        *ioerr = 1;
        return -1;
    }
    while (left > 0) {
        size_t n = left > sizeof buf ? sizeof buf : (size_t)left;
        if (zero) {
            memset(buf, 0, n);
        } else {
            size_t got = fread(buf, 1, n, rnd);
            if (got != n) {
                if (got > 0) n = got;
                else { errno = EIO; *ioerr = 1; return -1; }
            }
        }
        if (cu_write_all(fd, buf, n) != (ssize_t)n) {
            *ioerr = 1;
            return -1;
        }
        left -= n;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, force = 0, remove_file = 0, verbose = 0, exact = 0, zero = 0;
    long iterations = 3;
    const char *size_arg = NULL, *rand_arg = NULL;
    uint64_t fixed_size = 0;
    int have_size = 0;
    int status = 0, i;
    FILE *rnd = NULL;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "fn:R:s:uvxz")) != -1) {
        switch (opt) {
        case 'f': force = 1; break;
        case 'n': {
            char *end = NULL;
            errno = 0;
            iterations = strtol(optarg, &end, 10);
            if (errno || !end || *end != '\0' || iterations < 0) {
                cu_error(0, 0, "invalid number of iterations: '%s'", optarg);
                return 1;
            }
            break;
        }
        case 'R': rand_arg = optarg; break;
        case 's': size_arg = optarg; break;
        case 'u': remove_file = 1; break;
        case 'v': verbose = 1; break;
        case 'x': exact = 1; break;
        case 'z': zero = 1; break;
        default: return 1;
        }
    }
    if (size_arg) {
        if (parse_size(size_arg, &fixed_size) != 0) {
            cu_error(0, 0, "invalid file size: '%s'", size_arg);
            return 1;
        }
        have_size = 1;
    }
    if (optind == argc) {
        cu_error(0, 0, "missing file operand");
        return 1;
    }
    rnd = fopen(rand_arg ? rand_arg : "/dev/urandom", "rb");
    if (!rnd) {
        cu_error(1, errno, "%s", rand_arg ? rand_arg : "/dev/urandom");
        return 1;
    }
    for (i = optind; i < argc; i++) {
        const char *path = argv[i];
        int fd;
        struct stat st;
        uint64_t target = 0;
        int is_stdout = strcmp(path, "-") == 0;
        int ioerr = 0;
        long pass;

        if (is_stdout) {
            fd = STDOUT_FILENO;
            if (have_size) target = fixed_size;
        } else {
            fd = open(path, O_WRONLY);
            if (fd < 0 && force && (errno == EACCES || errno == EROFS)) {
                struct stat pst;
                if (stat(path, &pst) == 0) {
                    chmod(path, pst.st_mode | S_IWUSR);
                    fd = open(path, O_WRONLY);
                }
            }
            if (fd < 0) {
                cu_error(0, errno, "%s: failed to open for writing", path);
                status = 1;
                continue;
            }
            if (fstat(fd, &st) != 0) {
                cu_error(0, errno, "%s", path);
                close(fd);
                status = 1;
                continue;
            }
            if (have_size) {
                target = fixed_size;
            } else if (S_ISREG(st.st_mode)) {
                uint64_t sz = (uint64_t)st.st_size;
                uint64_t bs = st.st_blksize > 0 ? (uint64_t)st.st_blksize : 4096;
                target = exact || sz == 0 ? sz : ((sz + bs - 1) / bs) * bs;
            } else {
                target = 0;
            }
        }
        for (pass = 0; pass < iterations; pass++) {
            if (verbose)
                fprintf(stderr, "%s: %s: pass %ld/%ld (random)\n",
                        cu_prog, path, pass + 1, iterations);
            if (fill_write(fd, 0, rnd, target, &ioerr) != 0) {
                cu_error(0, errno, "%s: error writing", path);
                status = 1;
                break;
            }
        }
        if (!ioerr && zero) {
            if (verbose)
                fprintf(stderr, "%s: %s: pass (zero)\n", cu_prog, path);
            if (fill_write(fd, 1, rnd, target, &ioerr) != 0) {
                cu_error(0, errno, "%s: error writing", path);
                status = 1;
            }
        }
        if (!is_stdout) {
            if (close(fd) != 0) {
                cu_error(0, errno, "%s", path);
                status = 1;
            }
            if (remove_file && !ioerr) {
                if (unlink(path) != 0) {
                    cu_error(0, errno, "%s: failed to remove", path);
                    status = 1;
                }
            }
        } else {
            fflush(stdout);
        }
    }
    fclose(rnd);
    return status;
}
