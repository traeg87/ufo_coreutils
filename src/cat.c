#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define BUFSZ 65536

struct cat_opts {
    int number, number_nonblank, squeeze, show_ends, show_tabs, show_nonprinting;
};

static int show_char(unsigned char c, const struct cat_opts *o)
{
    if (c == '\t') {
        if (o->show_tabs) { fputs("^I", stdout); return 0; }
        putchar('\t');
        return 0;
    }
    if (c < 0x20) {
        if (o->show_nonprinting) { putchar('^'); putchar(c + 64); }
        else putchar(c);
        return 0;
    }
    if (c == 0x7f) {
        if (o->show_nonprinting) fputs("^?", stdout);
        else putchar(c);
        return 0;
    }
    if (c >= 0x80) {
        if (o->show_nonprinting) {
            unsigned char l = c & 0x7f;
            fputs("M-", stdout);
            if (l < 0x20) { putchar('^'); putchar(l + 64); }
            else if (l == 0x7f) fputs("^?", stdout);
            else putchar(l);
        } else putchar(c);
        return 0;
    }
    putchar(c);
    return 0;
}

static int cat_transform(FILE *fp, const char *name, struct cat_opts *o,
                         unsigned long long *lineno, int *was_blank)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int status = 0;
    while ((n = getline(&line, &cap, fp)) >= 0) {
        size_t len = (size_t)n;
        int has_nl = len > 0 && line[len - 1] == '\n';
        size_t body = has_nl ? len - 1 : len;
        int blank = body == 0;
        size_t k;
        if (o->squeeze && blank && *was_blank) continue;
        *was_blank = blank;
        if ((o->number && !(o->number_nonblank && blank)) ||
            (o->number_nonblank && !blank && !o->number)) {
            (*lineno)++;
            printf("%6llu\t", *lineno);
        } else if (o->number_nonblank && !blank && o->number) {
            (*lineno)++;
            printf("%6llu\t", *lineno);
        }
        for (k = 0; k < body; k++) show_char((unsigned char)line[k], o);
        if (o->show_ends && has_nl) putchar('$');
        if (has_nl) putchar('\n');
        if (len && ferror(stdout)) { status = 1; break; }
    }
    if (ferror(fp)) {
        cu_error(0, errno, "%s: read error", name);
        status = 1;
    }
    free(line);
    return status;
}

int main(int argc, char **argv)
{
    int opt, status = 0, i;
    char buf[BUFSZ];
    struct cat_opts o;
    unsigned long long lineno = 0;
    int was_blank = 0;
    int transform;

    memset(&o, 0, sizeof o);
    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "unbsETAv")) != -1) {
        switch (opt) {
        case 'u': break; /* Unbuffered: raw I/O is already used. */
        case 'n': o.number = 1; break;
        case 'b': o.number_nonblank = 1; break;
        case 's': o.squeeze = 1; break;
        case 'E': o.show_ends = 1; break;
        case 'T': o.show_tabs = 1; break;
        case 'A': o.show_ends = o.show_tabs = o.show_nonprinting = 1; break;
        case 'v': o.show_nonprinting = 1; break;
        default: return 2;
        }
    }
    transform = o.number || o.number_nonblank || o.squeeze || o.show_ends ||
                o.show_tabs || o.show_nonprinting;
    if (optind == argc) {
        static char *stdin_args[] = { "-", NULL };
        argv = stdin_args;
        argc = 1;
        optind = 0;
    }
    for (i = optind; i < argc; i++) {
        int fd;
        int is_stdin = (strcmp(argv[i], "-") == 0);
        if (is_stdin) {
            fd = STDIN_FILENO;
        } else {
            fd = open(argv[i], O_RDONLY);
            if (fd < 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
        }
        if (transform) {
            FILE *fp = fdopen(is_stdin ? dup(fd) : fd, "r");
            if (!fp) {
                cu_error(0, errno, "%s", is_stdin ? "-" : argv[i]);
                if (!is_stdin) close(fd);
                status = 1;
                continue;
            }
            if (cat_transform(fp, is_stdin ? "-" : argv[i], &o, &lineno, &was_blank) != 0)
                status = 1;
            if (fclose(fp) != 0) {
                cu_error(0, errno, "%s", is_stdin ? "-" : argv[i]);
                status = 1;
            }
            continue;
        }
        for (;;) {
            ssize_t n = read(fd, buf, sizeof buf);
            if (n < 0) {
                if (errno == EINTR) continue;
                cu_error(0, errno, "%s", is_stdin ? "-" : argv[i]);
                status = 1;
                break;
            }
            if (n == 0) break;
            if (cu_write_all(STDOUT_FILENO, buf, (size_t)n) < 0) {
                cu_error(0, errno, "write error");
                return 1;
            }
        }
        if (!is_stdin && close(fd) != 0) {
            cu_error(0, errno, "%s", argv[i]);
            status = 1;
        }
    }
    if (transform && (fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
