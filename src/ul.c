#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int convert(FILE *fp, int indicated)
{
    int c, prev = -1, pending_bs = 0;
    int status = 0;
    (void)indicated;
    while ((c = fgetc(fp)) != EOF) {
        if (c == '\b') { pending_bs = 1; continue; }
        if (pending_bs) {
            pending_bs = 0;
            if (c == '_' || c == '-') continue;
            if (prev >= 0) {
                if (c == prev) continue;
                putchar(prev);
            }
            prev = c;
            putchar(c);
            prev = -1;
            continue;
        }
        if (c == '_' && prev >= 0) {
            putchar('\b');
            prev = c;
            continue;
        }
        putchar(c);
        prev = c;
    }
    if (ferror(fp)) status = 1;
    return status;
}

int main(int argc, char **argv)
{
    int opt, indicated = 0, status = 0, i;
    const char *term = NULL;
    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "t:T:i")) != -1) {
        switch (opt) {
        case 't': case 'T': term = optarg; break;
        case 'i': indicated = 1; break;
        default: return 2;
        }
    }
    (void)term;
    if (optind == argc) {
        if (convert(stdin, indicated) != 0) { cu_error(0, errno, "read error"); status = 1; }
    } else {
        for (i = optind; i < argc; i++) {
            FILE *fp = fopen(argv[i], "r");
            if (!fp) { cu_error(0, errno, "%s", argv[i]); status = 1; continue; }
            if (convert(fp, indicated) != 0) { cu_error(0, errno, "%s: read error", argv[i]); status = 1; }
            fclose(fp);
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
