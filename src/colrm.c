#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int parse_col(const char *s, unsigned long long *out)
{
    char *ep;
    unsigned long long v;
    if (!*s || !isdigit((unsigned char)*s)) return -1;
    errno = 0;
    v = strtoull(s, &ep, 10);
    if (errno || *ep || v == 0) return -1;
    *out = v;
    return 0;
}

int main(int argc, char **argv)
{
    int opt;
    unsigned long long start = 1, end = ULLONG_MAX;
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int status = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "")) != -1) return 2;
    if (argc - optind > 2) { cu_error(2, 0, "usage: colrm [start [end]]"); return 2; }
    if (optind < argc && parse_col(argv[optind], &start) != 0) {
        cu_error(1, 0, "invalid column '%s'", argv[optind]);
        return 1;
    }
    if (optind + 1 < argc && parse_col(argv[optind + 1], &end) != 0) {
        cu_error(1, 0, "invalid column '%s'", argv[optind + 1]);
        return 1;
    }
    if (end < start) end = start;
    while ((n = getline(&line, &cap, stdin)) >= 0) {
        unsigned long long col = 0;
        size_t i;
        for (i = 0; i < (size_t)n; i++) {
            unsigned char c = (unsigned char)line[i];
            if (c == '\n') { putchar('\n'); continue; }
            if (c == '\t') {
                unsigned long long next = (col / 8 + 1) * 8;
                col = next;
                if (!(col >= start && col <= end)) putchar('\t');
                continue;
            }
            col++;
            if (col < start || col > end) putchar(c);
        }
    }
    if (ferror(stdin)) { cu_error(0, errno, "read error"); status = 1; }
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    free(line);
    return status;
}
