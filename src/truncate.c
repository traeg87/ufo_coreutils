#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int parse_size(const char *s, int *op, unsigned long long *out)
{
    const char *p = s;
    unsigned long long v = 0, mul = 1;
    int digits = 0;

    *op = '=';
    if (*p == '+' || *p == '-' || *p == '<' || *p == '>' || *p == '/' || *p == '%') {
        *op = *p++;
    }
    if (!*p) return -1;
    if (*p == '0' && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
        if (!*p) return -1;
        for (; *p; p++) {
            int d;
            if (*p >= '0' && *p <= '9') d = *p - '0';
            else if (*p >= 'a' && *p <= 'f') d = *p - 'a' + 10;
            else if (*p >= 'A' && *p <= 'F') d = *p - 'A' + 10;
            else return -1;
            if (v > (ULLONG_MAX - (unsigned)d) / 16) return -1;
            v = v * 16 + (unsigned)d;
            digits = 1;
        }
    } else {
        for (; isdigit((unsigned char)*p); p++) {
            unsigned d = (unsigned)(*p - '0');
            if (v > (ULLONG_MAX - d) / 10) return -1;
            v = v * 10 + d;
            digits = 1;
        }
    }
    if (!digits) return -1;
    if (*p) {
        int base = 1024;
        if (*p == 'b') { mul = 512; p++; }
        else {
            switch (*p) {
            case 'K': mul = 1024ULL; break;
            case 'M': mul = 1024ULL * 1024; break;
            case 'G': mul = 1024ULL * 1024 * 1024; break;
            case 'T': mul = 1024ULL * 1024 * 1024 * 1024; break;
            case 'P': mul = 1024ULL * 1024 * 1024 * 1024 * 1024; break;
            default: return -1;
            }
            p++;
            if (*p == 'B' || *p == 'b') { base = 1000; p++; }
            else if (*p == 'i' && (p[1] == 'B' || p[1] == 'b')) { base = 1024; p += 2; }
            if (base == 1000) {
                unsigned long long b = 1000ULL;
                switch (*(p - 3)) {
                case 'K': b = 1000ULL; break;
                case 'M': b = 1000000ULL; break;
                case 'G': b = 1000000000ULL; break;
                case 'T': b = 1000000000000ULL; break;
                default: b = 1000ULL; break;
                }
                mul = b;
            }
        }
        if (*p) return -1;
    }
    if (mul != 0 && v > ULLONG_MAX / mul) return -1;
    *out = v * mul;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    const char *sizespec = NULL, *ref = NULL;
    int no_create = 0;
    int op = '=';
    unsigned long long size = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "s:cor:")) != -1) {
        switch (opt) {
        case 's': sizespec = optarg; break;
        case 'c': no_create = 1; break;
        case 'o': break;
        case 'r': ref = optarg; break;
        default: return 2;
        }
    }
    if (!sizespec && !ref) {
        cu_error(2, 0, "you must specify either -s or -r");
        return 2;
    }
    if (sizespec && parse_size(sizespec, &op, &size) != 0) {
        cu_error(2, 0, "invalid size '%s'", sizespec);
        return 2;
    }
    if (optind == argc) {
        cu_error(2, 0, "missing file operand");
        return 2;
    }
    for (i = optind; i < argc; i++) {
        struct stat st;
        unsigned long long cur = 0, target;
        int fd;
        if (ref) {
            if (stat(ref, &st) != 0) {
                cu_error(0, errno, "%s", ref);
                status = 1;
                break;
            }
            cur = (unsigned long long)st.st_size;
            target = cur;
        } else {
            fd = open(argv[i], no_create ? O_WRONLY : (O_WRONLY | O_CREAT), 0666);
            if (fd < 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
            if (fstat(fd, &st) == 0) cur = (unsigned long long)st.st_size;
            switch (op) {
            case '=': target = size; break;
            case '+': target = cur + size; break;
            case '-':
                target = size > cur ? 0 : cur - size;
                break;
            case '<': target = cur > size ? size : cur; break;
            case '>': target = cur < size ? size : cur; break;
            case '/':
                if (size == 0) { target = cur; break; }
                target = (cur / size) * size;
                break;
            case '%':
                if (size == 0) { target = cur; break; }
                target = ((cur + size - 1) / size) * size;
                break;
            default: target = cur; break;
            }
            if (target > (unsigned long long)LLONG_MAX) {
                cu_error(0, EOVERFLOW, "%s", argv[i]);
                close(fd);
                status = 1;
                continue;
            }
            if (ftruncate(fd, (off_t)target) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
            if (close(fd) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
            continue;
        }
        if (ref) {
            fd = open(argv[i], no_create ? O_WRONLY : (O_WRONLY | O_CREAT), 0666);
            if (fd < 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
            if (ftruncate(fd, (off_t)target) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
            if (close(fd) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
        }
    }
    return status;
}
