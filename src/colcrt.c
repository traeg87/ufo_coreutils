#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int filter(FILE *fp, int no_under, int half_lines)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int status = 0;
    int first_half = 1;
    while ((n = getline(&line, &cap, fp)) >= 0) {
        char *text = NULL;
        unsigned char *under = NULL;
        size_t len = 0, tcap = 0, ncol = 0, i;
        int has_under = 0;
        for (i = 0; i < (size_t)n; i++) {
            unsigned char c = (unsigned char)line[i];
            if (c == '\n' || c == '\r') break;
            if (c == '\b') continue;
            if (len == tcap) {
                tcap = tcap ? tcap * 2 : 64;
                text = cu_xrealloc(text, tcap);
                under = cu_xrealloc(under, tcap);
            }
            if (c == '_') {
                text[len] = ' ';
                under[len] = 1;
                has_under = 1;
                ncol = len + 1;
            } else {
                text[len] = (char)c;
                under[len] = 0;
                ncol = len + 1;
            }
            len++;
        }
        if (half_lines && first_half) { putchar('\n'); first_half = 0; }
        if (len > 0) fwrite(text, 1, len, stdout);
        putchar('\n');
        if (half_lines) putchar('\n');
        if (has_under && !no_under) {
            size_t last = 0;
            for (i = 0; i < len; i++) if (under[i]) last = i;
            for (i = 0; i <= last; i++) putchar(under[i] ? '-' : ' ');
            putchar('\n');
        }
        (void)ncol;
        free(text);
        free(under);
    }
    if (ferror(fp)) status = 1;
    free(line);
    return status;
}

int main(int argc, char **argv)
{
    int no_under = 0, half_lines = 0, status = 0, i;
    const char *files[1024];
    int nfiles = 0;

    cu_init(argv[0]);
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--") == 0) {
            for (i++; i < argc && nfiles < 1024; i++) files[nfiles++] = argv[i];
            break;
        }
        if (strcmp(argv[i], "-") == 0) { no_under = 1; continue; }
        if (strcmp(argv[i], "-2") == 0) { half_lines = 1; continue; }
        if (argv[i][0] == '-' && argv[i][1] != '\0') {
            cu_error(0, 0, "unrecognized option '%s'", argv[i]);
            return 2;
        }
        if (nfiles < 1024) files[nfiles++] = argv[i];
    }
    if (nfiles == 0) {
        if (filter(stdin, no_under, half_lines) != 0) { cu_error(0, errno, "read error"); status = 1; }
    } else {
        for (i = 0; i < nfiles; i++) {
            FILE *fp = fopen(files[i], "r");
            if (!fp) { cu_error(0, errno, "%s", files[i]); status = 1; continue; }
            if (filter(fp, no_under, half_lines) != 0) { cu_error(0, errno, "%s: read error", files[i]); status = 1; }
            fclose(fp);
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
