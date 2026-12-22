#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int opt, zero = 0;
    const char *s;
    size_t len, n, i, leading = 0;
    char *out;
    size_t olen;
    char term;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "z")) != -1) {
        switch (opt) {
        case 'z': zero = 1; break;
        default: return 2;
        }
    }
    if (argc - optind != 1) {
        cu_error(2, 0, "usage: dirname string");
        return 2;
    }
    term = zero ? '\0' : '\n';
    s = argv[optind];
    len = strlen(s);
    if (len == 0) {
        fwrite(".", 1, 1, stdout); putchar(term);
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }
    while (leading < len && s[leading] == '/') leading++;
    if (leading == len) {
        const char *r = leading == 2 ? "//" : "/";
        fwrite(r, 1, strlen(r), stdout); putchar(term);
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }
    n = len;
    while (n > 0 && s[n - 1] == '/') n--;
    i = n;
    while (i > 0 && s[i - 1] != '/') i--;
    if (i == 0) {
        fwrite(".", 1, 1, stdout); putchar(term);
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }
    olen = i;
    while (olen > 0 && s[olen - 1] == '/') olen--;
    if (olen == 0) {
        const char *r = leading == 2 ? "//" : "/";
        fwrite(r, 1, strlen(r), stdout); putchar(term);
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }
    out = cu_xstrndup(s, olen);
    if (olen == 1 && leading == 2) {
        free(out);
        out = cu_xstrdup("//");
    }
    fputs(out, stdout);
    putchar(term);
    free(out);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        return 1;
    }
    return 0;
}
