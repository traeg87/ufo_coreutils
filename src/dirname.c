#include "cu.h"

#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    const char *s;
    size_t len, n, i, leading = 0;
    int idx = 1;
    char *out;
    size_t olen;

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) idx = 2;
    if (argc - idx != 1) {
        cu_error(2, 0, "usage: dirname string");
        return 2;
    }
    s = argv[idx];
    len = strlen(s);
    if (len == 0) {
        puts(".");
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }
    while (leading < len && s[leading] == '/') leading++;
    if (leading == len) {
        /* All slashes: "//" stays "//", otherwise "/". */
        puts(leading == 2 ? "//" : "/");
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }
    /* Remove trailing slashes. */
    n = len;
    while (n > 0 && s[n - 1] == '/') n--;
    /* Find last slash before the final component. */
    i = n;
    while (i > 0 && s[i - 1] != '/') i--;
    if (i == 0) {
        puts(".");
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }
    olen = i;
    while (olen > 0 && s[olen - 1] == '/') olen--;
    if (olen == 0) {
        puts(leading == 2 ? "//" : "/");
        return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
    }
    /* Preserve exactly two leading slashes. */
    out = cu_xstrndup(s, olen);
    if (olen == 1 && leading == 2) {
        free(out);
        out = cu_xstrdup("//");
    }
    puts(out);
    free(out);
    return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
}
