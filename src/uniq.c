#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned long long skip_fields, skip_chars, check_chars = ~0ULL;
static char line_delim = '\n';

/* Compute key start offset: skip_fields blank-separated fields, then skip_chars chars. */
static size_t key_offset(const char *line, ssize_t len)
{
    ssize_t i = 0;
    unsigned long long f;
    for (f = 0; f < skip_fields && i < len; f++) {
        while (i < len && (line[i] == ' ' || line[i] == '\t')) i++;
        while (i < len && line[i] != ' ' && line[i] != '\t') i++;
    }
    {
        unsigned long long rem = (unsigned long long)(len - i);
        if (skip_chars >= rem) i = len;
        else i += (ssize_t)skip_chars;
    }
    return (size_t)i;
}

struct line {
    char *s;
    ssize_t len;
    ssize_t content;
    size_t key;
};

static int key_equal(const struct line *a, const struct line *b, int icase)
{
    ssize_t alen = a->content - (ssize_t)a->key;
    ssize_t blen = b->content - (ssize_t)b->key;
    ssize_t i;
    if (check_chars != ~0ULL) {
        if ((unsigned long long)alen > check_chars) alen = (ssize_t)check_chars;
        if ((unsigned long long)blen > check_chars) blen = (ssize_t)check_chars;
    }
    if (alen != blen) return 0;
    if (!icase) return memcmp(a->s + a->key, b->s + b->key, (size_t)alen) == 0;
    for (i = 0; i < alen; i++) {
        unsigned char ca = (unsigned char)a->s[a->key + (size_t)i];
        unsigned char cb = (unsigned char)b->s[b->key + (size_t)i];
        if (tolower(ca) != tolower(cb)) return 0;
    }
    return 1;
}

static void emit_line(FILE *out, const char *s, ssize_t len, int cflag,
                      unsigned long long count)
{
    if (cflag) fprintf(out, "%7llu ", count);
    fwrite(s, 1, (size_t)len, out);
    if (len == 0 || s[len - 1] != line_delim) fputc(line_delim, out);
}

static void flush_group(struct line **grp, size_t *ngrp, size_t *capgrp,
                        FILE *out, int cflag, int dflag, int uflag,
                        int all_rep, int sep_mode, int *printed_group)
{
    size_t i;
    int show = 1;
    if (*ngrp == 0) return;
    if (dflag && *ngrp == 1) show = 0;
    if (uflag && *ngrp > 1) show = 0;
    if (all_rep) show = (*ngrp > 1);
    if (show) {
        if (all_rep && sep_mode == 1) fputc(line_delim, out);
        if (all_rep && sep_mode == 2 && *printed_group) fputc(line_delim, out);
        if (all_rep) {
            for (i = 0; i < *ngrp; i++)
                emit_line(out, (*grp)[i].s, (*grp)[i].len, 0, 1);
        } else {
            emit_line(out, (*grp)[0].s, (*grp)[0].len, cflag, *ngrp);
        }
        *printed_group = 1;
    }
    for (i = 0; i < *ngrp; i++) free((*grp)[i].s);
    *ngrp = 0;
    (void)capgrp;
}

int main(int argc, char **argv)
{
    int opt;
    int cflag = 0, dflag = 0, uflag = 0, iflag = 0, all_rep = 0;
    int sep_mode = 0; /* 0 none, 1 prepend, 2 separate */
    int zero = 0;
    int status = 0;
    const char *in_path = NULL, *out_path = NULL;
    FILE *in = stdin, *out = stdout;
    struct line *grp = NULL;
    size_t ngrp = 0, capgrp = 0;
    char *cur = NULL;
    size_t ccap = 0;
    ssize_t clen;
    int have_prev = 0;
    int same_file = 0;
    int printed_group = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "cdD::if:s:uw:z")) != -1) {
        switch (opt) {
        case 'c': cflag = 1; break;
        case 'd': dflag = 1; break;
        case 'D':
            all_rep = 1;
            if (optarg) {
                if (strcmp(optarg, "none") == 0) sep_mode = 0;
                else if (strcmp(optarg, "prepend") == 0) sep_mode = 1;
                else if (strcmp(optarg, "separate") == 0) sep_mode = 2;
                else {
                    cu_error(1, 0, "invalid argument '%s' for '--all-repeated'", optarg);
                    return 1;
                }
            }
            break;
        case 'i': iflag = 1; break;
        case 'u': uflag = 1; break;
        case 'f': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v < 0) { cu_error(2, 0, "invalid field count '%s'", optarg); return 2; }
            skip_fields = (unsigned long long)v;
            break;
        }
        case 's': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v < 0) { cu_error(2, 0, "invalid character count '%s'", optarg); return 2; }
            skip_chars = (unsigned long long)v;
            break;
        }
        case 'w': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v < 0) { cu_error(2, 0, "invalid character count '%s'", optarg); return 2; }
            check_chars = (unsigned long long)v;
            break;
        }
        case 'z': zero = 1; break;
        default: return 2;
        }
    }
    if (all_rep && cflag) {
        cu_error(1, 0, "printing all duplicated lines and repeat counts is meaningless");
        return 1;
    }
    if (argc - optind > 2) {
        cu_error(2, 0, "usage: uniq [-cduiD] [-f fields] [-s chars] [input [output]]");
        return 2;
    }
    if (optind < argc) in_path = argv[optind];
    if (optind + 1 < argc) out_path = argv[optind + 1];
    if (in_path && strcmp(in_path, "-") != 0) {
        if (out_path && strcmp(out_path, "-") != 0) {
            struct stat a, b;
            if (stat(in_path, &a) == 0 && stat(out_path, &b) == 0 &&
                a.st_dev == b.st_dev && a.st_ino == b.st_ino)
                same_file = 1;
        }
        in = fopen(in_path, "r");
        if (!in) { cu_error(0, errno, "%s", in_path); return 1; }
        if (same_file) {
            FILE *tmp = tmpfile();
            char buf[65536];
            size_t n;
            if (!tmp) { cu_error(1, errno, "tmpfile"); return 1; }
            while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, tmp);
            fclose(in);
            rewind(tmp);
            in = tmp;
        }
    }
    if (out_path && strcmp(out_path, "-") != 0) {
        out = fopen(out_path, "w");
        if (!out) { cu_error(0, errno, "%s", out_path); if (in != stdin) fclose(in); return 1; }
    }

    if (zero) line_delim = '\0';
    for (;;) {
        ssize_t ccontent;
        struct line nl;
        clen = getdelim(&cur, &ccap, line_delim, in);
        if (clen < 0) break;
        ccontent = clen;
        if (ccontent > 0 && cur[ccontent - 1] == line_delim) ccontent--;
        nl.s = cu_xmalloc((size_t)clen + 1);
        memcpy(nl.s, cur, (size_t)clen);
        nl.s[clen] = '\0';
        nl.len = clen;
        nl.content = ccontent;
        nl.key = key_offset(cur, ccontent);
        if (have_prev && key_equal(&grp[0], &nl, iflag)) {
            if (ngrp == capgrp) {
                capgrp = capgrp ? capgrp * 2 : 16;
                grp = cu_xrealloc(grp, capgrp * sizeof *grp);
            }
            grp[ngrp++] = nl;
        } else {
            if (have_prev)
                flush_group(&grp, &ngrp, &capgrp, out, cflag, dflag, uflag,
                            all_rep, sep_mode, &printed_group);
            if (ngrp == capgrp) {
                capgrp = capgrp ? capgrp * 2 : 16;
                grp = cu_xrealloc(grp, capgrp * sizeof *grp);
            }
            grp[ngrp++] = nl;
            have_prev = 1;
        }
    }
    if (have_prev)
        flush_group(&grp, &ngrp, &capgrp, out, cflag, dflag, uflag,
                    all_rep, sep_mode, &printed_group);

    if (ferror(in)) { cu_error(0, errno, "%s: read error", in_path ? in_path : "standard input"); status = 1; }
    if (in != stdin) fclose(in);
    if (out != stdout) {
        if (fclose(out) != 0) { cu_error(0, errno, "%s", out_path); status = 1; }
    } else if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    free(cur);
    free(grp);
    return status;
}
