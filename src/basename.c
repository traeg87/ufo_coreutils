#include "cu.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

static int emit_name(const char *s, const char *suffix, char term)
{
    size_t len = strlen(s), end, start;
    if (len == 0) {
        if (putchar(term) == EOF) return -1;
        return 0;
    }
    end = len;
    while (end > 0 && s[end - 1] == '/') end--;
    if (end == 0) {
        if (fwrite("/", 1, 1, stdout) != 1 || putchar(term) == EOF) return -1;
        return 0;
    }
    start = end;
    while (start > 0 && s[start - 1] != '/') start--;
    {
        size_t rlen = end - start;
        if (suffix) {
            size_t slen = strlen(suffix);
            if (slen > 0 && slen <= rlen &&
                memcmp(s + start + rlen - slen, suffix, slen) == 0)
                rlen -= slen;
            if (rlen == 0) rlen = end - start;
        }
        if (fwrite(s + start, 1, rlen, stdout) != rlen || putchar(term) == EOF)
            return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, multiple = 0, zero = 0, status = 0;
    const char *suffix = NULL;
    int i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "as:z")) != -1) {
        switch (opt) {
        case 'a': multiple = 1; break;
        case 's': suffix = optarg; multiple = 1; break;
        case 'z': zero = 1; break;
        default: return 2;
        }
    }
    if (optind >= argc || (!multiple && argc - optind > 2)) {
        cu_error(2, 0, "usage: basename string [suffix]");
        return 2;
    }
    if (!multiple && argc - optind == 2) {
        if (emit_name(argv[optind], argv[optind + 1], zero ? '\0' : '\n') != 0) {
            cu_error(0, errno, "write error");
            status = 1;
        }
    } else {
        for (i = optind; i < argc; i++) {
            if (emit_name(argv[i], suffix, zero ? '\0' : '\n') != 0) {
                cu_error(0, errno, "write error");
                status = 1;
                break;
            }
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
