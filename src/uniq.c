#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned long long skip_fields, skip_chars;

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

int main(int argc, char **argv)
{
    int opt;
    int cflag = 0, dflag = 0, uflag = 0, status = 0;
    const char *in_path = NULL, *out_path = NULL;
    FILE *in = stdin, *out = stdout;
    char *prev = NULL, *cur = NULL;
    size_t pcap = 0, ccap = 0;
    ssize_t plen = 0, clen, pcontent = 0;
    size_t pkey = 0, ckey = 0;
    unsigned long long count = 0;
    int have_prev = 0;
    int same_file = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "cduf:s:")) != -1) {
        switch (opt) {
        case 'c': cflag = 1; break;
        case 'd': dflag = 1; break;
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
        default: return 2;
        }
    }
    if (argc - optind > 2) {
        cu_error(2, 0, "usage: uniq [-cdu] [-f fields] [-s chars] [input [output]]");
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
            /* Copy input to a temporary stream so we do not truncate it. */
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

    for (;;) {
        ssize_t ccontent;
        clen = getline(&cur, &ccap, in);
        if (clen < 0) break;
        ccontent = clen;
        if (ccontent > 0 && cur[ccontent - 1] == '\n') ccontent--;
        ckey = key_offset(cur, ccontent);
        if (have_prev && ccontent - (ssize_t)ckey == pcontent - (ssize_t)pkey &&
            memcmp(cur + ckey, prev + pkey, (size_t)(ccontent - (ssize_t)ckey)) == 0) {
            count++;
            continue;
        }
        if (have_prev) {
            int show = 1;
            if (dflag && count == 1) show = 0;
            if (uflag && count > 1) show = 0;
            if (show) {
                if (cflag) fprintf(out, "%7llu ", count);
                fwrite(prev, 1, (size_t)plen, out);
                if (plen == 0 || prev[plen - 1] != '\n') fputc('\n', out);
            }
        }
        {
            char *t = prev; size_t tc = pcap;
            prev = cur; pcap = ccap;
            cur = t; ccap = tc;
        }
        plen = clen;
        pcontent = ccontent;
        pkey = ckey;
        have_prev = 1;
        count = 1;
    }
    if (have_prev) {
        int show = 1;
        if (dflag && count == 1) show = 0;
        if (uflag && count > 1) show = 0;
        if (show) {
            if (cflag) fprintf(out, "%7llu ", count);
            fwrite(prev, 1, (size_t)plen, out);
            if (plen == 0 || prev[plen - 1] != '\n') fputc('\n', out);
        }
    }
    if (ferror(in)) { cu_error(0, errno, "%s: read error", in_path ? in_path : "standard input"); status = 1; }
    if (in != stdin) fclose(in);
    if (out != stdout) {
        if (fclose(out) != 0) { cu_error(0, errno, "%s", out_path); status = 1; }
    } else if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    free(prev);
    free(cur);
    return status;
}
