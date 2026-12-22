#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int reverse_stream(FILE *fp, int delim)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int status = 0;
    while ((n = getdelim(&line, &cap, delim, fp)) >= 0) {
        size_t len = (size_t)n;
        int has_delim = len > 0 && line[len - 1] == (char)delim;
        size_t body = has_delim ? len - 1 : len;
        size_t i;
        for (i = 0; i < body / 2; i++) {
            char t = line[i];
            line[i] = line[body - 1 - i];
            line[body - 1 - i] = t;
        }
        if (fwrite(line, 1, len, stdout) != len) { status = 1; break; }
    }
    if (ferror(fp)) { cu_error(0, errno, "read error"); status = 1; }
    free(line);
    return status;
}

int main(int argc, char **argv)
{
    int opt, zero = 0, status = 0, i;
    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "0")) != -1) {
        switch (opt) {
        case '0': zero = 1; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        if (reverse_stream(stdin, zero ? '\0' : '\n') != 0) status = 1;
    } else {
        for (i = optind; i < argc; i++) {
            FILE *fp;
            if (strcmp(argv[i], "-") == 0) fp = stdin;
            else {
                fp = fopen(argv[i], "r");
                if (!fp) { cu_error(0, errno, "%s", argv[i]); status = 1; continue; }
            }
            if (reverse_stream(fp, zero ? '\0' : '\n') != 0) status = 1;
            if (fp != stdin) fclose(fp);
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
