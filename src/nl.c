#include "cu.h"

#include <errno.h>
#include <ctype.h>
#include <regex.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum nl_type { T_ALL, T_NONEMPTY, T_NONE, T_REGEX };

struct nltype {
    enum nl_type type;
    char *re_str;
    regex_t re;
    int re_ok;
};

static int parse_type(const char *s, struct nltype *t)
{
    memset(t, 0, sizeof *t);
    if (strcmp(s, "a") == 0) t->type = T_ALL;
    else if (strcmp(s, "t") == 0) t->type = T_NONEMPTY;
    else if (strcmp(s, "n") == 0) t->type = T_NONE;
    else if (s[0] == 'p') {
        int rc;
        t->type = T_REGEX;
        t->re_str = cu_xstrdup(s + 1);
        rc = regcomp(&t->re, t->re_str, 0);
        if (rc != 0) return -1;
        t->re_ok = 1;
    } else return -1;
    return 0;
}

static int should_number(const struct nltype *t, const char *line)
{
    switch (t->type) {
    case T_ALL: return 1;
    case T_NONEMPTY: return line[0] != '\0';
    case T_NONE: return 0;
    case T_REGEX: return t->re_ok && regexec(&t->re, line, 0, NULL, 0) == 0;
    }
    return 0;
}

static void print_number(long long num, int width, const char *sep, int fmt)
{
    /* fmt: 0 = ln (left), 1 = rn (right, spaces), 2 = rz (right, zeros) */
    char buf[64];
    if (fmt == 2) {
        snprintf(buf, sizeof buf, "%0*lld", width, num);
        fputs(buf, stdout);
    } else if (fmt == 1) {
        snprintf(buf, sizeof buf, "%*lld", width, num);
        fputs(buf, stdout);
    } else {
        int len;
        snprintf(buf, sizeof buf, "%lld", num);
        fputs(buf, stdout);
        len = (int)strlen(buf);
        while (len < width) { fputs(" ", stdout); len++; }
    }
    fputs(sep, stdout);
}

static void print_blank(int width, const char *sep)
{
    int i;
    for (i = 0; i < width; i++) putchar(' ');
    fputs(sep, stdout);
}

int main(int argc, char **argv)
{
    int opt, status = 0;
    struct nltype body, header, footer;
    long long startnum = 1, incr = 1;
    int width = 6, fmt = 1, no_reset = 0, join_blank = 1;
    const char *sep = "\t";
    const char *delim = "\\:";
    const char *file = NULL;
    FILE *fp = stdin;
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    long long num = 1;
    int section = 1; /* 0 header, 1 body, 2 footer */
    long long blank_run = 0;
    int blank_counted = 0;
    char *hmark, *bmark, *fmark;

    cu_init(argv[0]);
    memset(&body, 0, sizeof body);
    memset(&header, 0, sizeof header);
    memset(&footer, 0, sizeof footer);
    if (parse_type("t", &body) != 0 || parse_type("n", &header) != 0 ||
        parse_type("n", &footer) != 0) {
        cu_error(1, 0, "internal parse error");
        return 1;
    }
    while ((opt = getopt(argc, argv, "pb:d:f:h:i:l:n:s:v:w:")) != -1) {
        switch (opt) {
        case 'p': no_reset = 1; break;
        case 'b': if (parse_type(optarg, &body) != 0) { cu_error(2, 0, "invalid type '%s'", optarg); return 2; } break;
        case 'h': if (parse_type(optarg, &header) != 0) { cu_error(2, 0, "invalid type '%s'", optarg); return 2; } break;
        case 'f': if (parse_type(optarg, &footer) != 0) { cu_error(2, 0, "invalid type '%s'", optarg); return 2; } break;
        case 'd': delim = optarg; break;
        case 'i': if (cu_parse_ll(optarg, &incr) != 0) { cu_error(2, 0, "invalid increment '%s'", optarg); return 2; } break;
        case 'l': { long long v; if (cu_parse_ll(optarg, &v) != 0 || v < 1) { cu_error(2, 0, "invalid blank count '%s'", optarg); return 2; } join_blank = (int)v; break; }
        case 'n': {
            if (strcmp(optarg, "ln") == 0) fmt = 0;
            else if (strcmp(optarg, "rn") == 0) fmt = 1;
            else if (strcmp(optarg, "rz") == 0) fmt = 2;
            else { cu_error(2, 0, "invalid number format '%s'", optarg); return 2; }
            break;
        }
        case 's': sep = optarg; break;
        case 'v': if (cu_parse_ll(optarg, &startnum) != 0) { cu_error(2, 0, "invalid start number '%s'", optarg); return 2; } break;
        case 'w': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v < 1) { cu_error(2, 0, "invalid width '%s'", optarg); return 2; }
            width = (int)v;
            break;
        }
        default: return 2;
        }
    }
    num = startnum;
    if (argc - optind > 1) {
        cu_error(2, 0, "usage: nl [-p] [-b type] [-d delim] [-f type] [-h type] [-i incr] [-l num] [-n format] [-s sep] [-v startnum] [-w width] [file]");
        return 2;
    }
    if (optind < argc) {
        file = argv[optind];
        fp = fopen(file, "r");
        if (!fp) { cu_error(0, errno, "%s", file); return 1; }
    }
    {
        size_t dl = strlen(delim);
        fmark = cu_xmalloc(dl + 1); memcpy(fmark, delim, dl + 1);
        bmark = cu_xmalloc(dl * 2 + 1); for (size_t k = 0; k < 2; k++) memcpy(bmark + k * dl, delim, dl); bmark[dl * 2] = '\0';
        hmark = cu_xmalloc(dl * 3 + 1); for (size_t k = 0; k < 3; k++) memcpy(hmark + k * dl, delim, dl); hmark[dl * 3] = '\0';
    }
    while ((len = getline(&line, &cap, fp)) >= 0) {
        size_t blen = (size_t)len;
        int had_nl = (blen > 0 && line[blen - 1] == '\n');
        if (had_nl) line[--blen] = '\0';
        if (strcmp(line, hmark) == 0) {
            section = 0;
            if (!no_reset) num = startnum;
            blank_run = 0;
            if (had_nl) putchar('\n');
            continue;
        }
        if (strcmp(line, bmark) == 0) {
            section = 1;
            blank_run = 0;
            if (had_nl) putchar('\n');
            continue;
        }
        if (strcmp(line, fmark) == 0) {
            section = 2;
            blank_run = 0;
            if (had_nl) putchar('\n');
            continue;
        }
        {
            struct nltype *t = section == 0 ? &header : (section == 1 ? &body : &footer);
            if (section == 1 && line[0] == '\0') {
                blank_run++;
                if (join_blank > 1 && blank_run >= join_blank) {
                    blank_run = 0;
                    if (!should_number(t, line)) {
                        print_blank(width, sep);
                        fputs(line, stdout);
                        if (had_nl) putchar('\n');
                        continue;
                    }
                } else if (join_blank > 1) {
                    print_blank(width, sep);
                    fputs(line, stdout);
                    if (had_nl) putchar('\n');
                    continue;
                }
            } else {
                blank_run = 0;
            }
            if (should_number(t, line)) {
                print_number(num, width, sep, fmt);
                num += incr;
            } else {
                print_blank(width, sep);
            }
            fputs(line, stdout);
            if (had_nl) putchar('\n');
        }
    }
    (void)blank_counted;
    if (ferror(fp)) { cu_error(0, errno, "%s: read error", file ? file : "standard input"); status = 1; }
    if (fp != stdin) fclose(fp);
    if (fflush(stdout) != 0) { cu_error(0, errno, "write error"); status = 1; }
    free(line);
    free(hmark); free(bmark); free(fmark);
    return status;
}
