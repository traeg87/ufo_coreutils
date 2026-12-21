#include "cu.h"

#include <errno.h>
#include <string.h>

int main(int argc, char **argv)
{
    const char *s;
    const char *suffix = NULL;
    size_t len, end, start;
    int i = 1;

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) i = 2;
    if (argc - i < 1 || argc - i > 2) {
        cu_error(2, 0, "usage: basename string [suffix]");
        return 2;
    }
    s = argv[i];
    if (argc - i == 2) suffix = argv[i + 1];
    len = strlen(s);
    if (len == 0) {
        putchar('\n');
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }

    /* All slashes: result is "/". */
    end = len;
    while (end > 0 && s[end - 1] == '/') end--;
    if (end == 0) {
        puts("/");
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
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
        if (fwrite(s + start, 1, rlen, stdout) != rlen || putchar('\n') == EOF ||
            (fflush(stdout) != 0 || ferror(stdout))) {
            cu_error(0, errno, "write error");
            return 1;
        }
    }
    return 0;
}
