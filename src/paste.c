#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct delim_list {
    char **v;      /* each entry is the delimiter string (empty for \0) */
    size_t n, cap;
};

struct input {
    FILE *fp;
    char *line;
    size_t cap;
    ssize_t len;
    int eof;
    int ok;
    const char *name;
};

static void add_delim(struct delim_list *d, const char *s, size_t n)
{
    char *e;
    if (d->n == d->cap) {
        d->cap = d->cap ? d->cap * 2 : 8;
        d->v = cu_xrealloc(d->v, d->cap * sizeof *d->v);
    }
    e = cu_xmalloc(n + 1);
    memcpy(e, s, n);
    e[n] = '\0';
    d->v[d->n++] = e;
}

static int parse_delims(const char *s, struct delim_list *d)
{
    while (*s) {
        if (*s == '\\') {
            s++;
            if (!*s) { add_delim(d, "\\", 1); break; }
            switch (*s) {
            case 'n': add_delim(d, "\n", 1); break;
            case 't': add_delim(d, "\t", 1); break;
            case '\\': add_delim(d, "\\", 1); break;
            case '0': add_delim(d, "", 0); break;
            default: add_delim(d, s, 1); break;
            }
            s++;
        } else {
            add_delim(d, s, 1);
            s++;
        }
    }
    if (d->n == 0) add_delim(d, "", 0);
    return 0;
}

static void put_delim(const struct delim_list *d, size_t *idx)
{
    const char *s = d->v[*idx % d->n];
    fputs(s, stdout);
    (*idx)++;
}

static int read_line(struct input *in, char term)
{
    if (in->eof) return 0;
    in->len = getdelim(&in->line, &in->cap, term, in->fp);
    if (in->len < 0) {
        if (ferror(in->fp)) {
            cu_error(0, errno, "%s: read error", in->name);
            in->ok = 0;
        }
        in->eof = 1;
        return 0;
    }
    if (in->len > 0 && in->line[in->len - 1] == term) {
        in->len--;
        in->line[in->len] = '\0';
    }
    return 1;
}

static int open_input(struct input *in, const char *path)
{
    memset(in, 0, sizeof *in);
    in->name = path;
    in->ok = 1;
    if (strcmp(path, "-") == 0) in->fp = stdin;
    else {
        in->fp = fopen(path, "r");
        if (!in->fp) {
            cu_error(0, errno, "%s", path);
            return -1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, serial = 0, status = 0, i, zero = 0;
    char term;
    size_t nfiles;
    struct delim_list delims = { NULL, 0, 0 };
    const char *dlist = "\t";

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "d:sz")) != -1) {
        switch (opt) {
        case 'd': dlist = optarg; break;
        case 's': serial = 1; break;
        case 'z': zero = 1; break;
        default: return 2;
        }
    }
    parse_delims(dlist, &delims);
    term = zero ? '\0' : '\n';
    nfiles = (size_t)(argc - optind);
    if (nfiles == 0) {
        static char *stdin_args[] = { "-", NULL };
        argv = stdin_args;
        argc = 1;
        optind = 0;
        nfiles = 1;
    }
    if (serial) {
        for (i = optind; i < argc; i++) {
            struct input in;
            size_t didx = 0;
            int any = 0, first = 1;
            if (open_input(&in, argv[i]) != 0) { status = 1; continue; }
            while (read_line(&in, term)) {
                if (!first) put_delim(&delims, &didx);
                fwrite(in.line, 1, (size_t)in.len, stdout);
                first = 0;
                any = 1;
            }
            if (any) putchar(term);
            if (!in.ok) status = 1;
            if (in.fp != stdin) fclose(in.fp);
            free(in.line);
        }
    } else {
        struct input *ins = cu_xcalloc(nfiles, sizeof *ins);
        int *open_ok = cu_xcalloc(nfiles, sizeof *open_ok);
        for (i = 0; i < (int)nfiles; i++) {
            if (open_input(&ins[i], argv[optind + i]) == 0) open_ok[i] = 1;
            else status = 1;
        }
        for (;;) {
            int have_any = 0;
            size_t didx = 0;
            for (i = 0; i < (int)nfiles; i++) {
                if (open_ok[i]) {
                    if (read_line(&ins[i], term)) have_any = 1;
                }
            }
            if (!have_any) break;
            for (i = 0; i < (int)nfiles; i++) {
                if (i > 0) put_delim(&delims, &didx);
                if (open_ok[i] && !ins[i].eof && ins[i].len >= 0 && ins[i].line)
                    fwrite(ins[i].line, 1, (size_t)ins[i].len, stdout);
            }
            putchar(term);
        }
        for (i = 0; i < (int)nfiles; i++) {
            if (open_ok[i] && !ins[i].ok) status = 1;
            if (open_ok[i] && ins[i].fp != stdin) fclose(ins[i].fp);
            free(ins[i].line);
        }
        free(ins);
        free(open_ok);
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    for (i = 0; i < (int)delims.n; i++) free(delims.v[i]);
    free(delims.v);
    return status;
}
