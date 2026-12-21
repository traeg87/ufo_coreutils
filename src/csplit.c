#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <regex.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum spec_type { SPEC_LINE, SPEC_SLASH, SPEC_PERCENT };

struct spec {
    enum spec_type type;
    long long line;
    char *pattern;
    regex_t re;
    int has_re;
    long long offset;
    long long repeat; /* -1 means {*} */
    int star;
};

static char **lines;
static size_t nlines;
static char *prefix = "xx";
static int digits = 2;
static int silent;
static int keep;
static int out_index;
static char **created;
static size_t ncreated, cap_created;
static int status;

static char *out_name(void)
{
    size_t pl = strlen(prefix);
    size_t cap = pl + (size_t)(digits > 20 ? digits : 20) + 2;
    char *name = cu_xmalloc(cap);
    snprintf(name, cap, "%s%0*d", prefix, digits, out_index);
    return name;
}

static int write_range(size_t from, size_t to)
{
    char *name = out_name();
    FILE *f = fopen(name, "wb");
    unsigned long long bytes = 0;
    size_t i;
    if (!f) {
        cu_error(0, errno, "cannot create '%s'", name);
        free(name);
        return -1;
    }
    if (ncreated == cap_created) {
        cap_created = cap_created ? cap_created * 2 : 16;
        created = cu_xrealloc(created, cap_created * sizeof *created);
    }
    created[ncreated++] = cu_xstrdup(name);
    for (i = from; i < to; i++) {
        size_t len = strlen(lines[i]);
        if (fwrite(lines[i], 1, len, f) != len) {
            cu_error(0, errno, "write error on '%s'", name);
            fclose(f);
            free(name);
            return -1;
        }
        bytes += len;
    }
    if (fclose(f) != 0) {
        cu_error(0, errno, "error closing '%s'", name);
        free(name);
        return -1;
    }
    if (!silent) printf("%llu\n", bytes);
    out_index++;
    free(name);
    return 0;
}

static void cleanup(void)
{
    size_t i;
    if (keep) return;
    for (i = 0; i < ncreated; i++) unlink(created[i]);
}

static int match_line(regex_t *re, size_t idx)
{
    char *s = lines[idx];
    size_t len = strlen(s);
    int had_nl = 0;
    int rc;
    if (len > 0 && s[len - 1] == '\n') { s[len - 1] = '\0'; had_nl = 1; }
    rc = regexec(re, s, 0, NULL, 0) == 0;
    if (had_nl) s[len - 1] = '\n';
    return rc;
}

static int parse_spec(const char *arg, struct spec *sp)
{
    memset(sp, 0, sizeof *sp);
    if (arg[0] == '/' || arg[0] == '%') {
        char delim = arg[0];
        const char *q = arg + 1;
        const char *end = NULL;
        char *pat;
        const char *off;
        while (*q) {
            if (*q == '\\' && q[1]) { q += 2; continue; }
            if (*q == delim) { end = q; break; }
            q++;
        }
        if (!end) {
            cu_error(0, 0, "invalid pattern '%s'", arg);
            return -1;
        }
        pat = cu_xmalloc((size_t)(end - (arg + 1)) + 1);
        memcpy(pat, arg + 1, (size_t)(end - (arg + 1)));
        pat[end - (arg + 1)] = '\0';
        sp->type = delim == '/' ? SPEC_SLASH : SPEC_PERCENT;
        sp->pattern = pat;
        if (regcomp(&sp->re, pat, 0) != 0) {
            cu_error(0, 0, "invalid regular expression '%s'", pat);
            free(pat);
            return -1;
        }
        sp->has_re = 1;
        off = end + 1;
        if (*off) {
            char *ep;
            errno = 0;
            sp->offset = strtoll(off, &ep, 10);
            if (errno || *ep) {
                cu_error(0, 0, "invalid offset '%s'", off);
                regfree(&sp->re);
                sp->has_re = 0;
                free(sp->pattern);
                sp->pattern = NULL;
                return -1;
            }
        }
        return 0;
    }
    {
        char *ep;
        errno = 0;
        sp->line = strtoll(arg, &ep, 10);
        if (errno || ep == arg || *ep || sp->line < 1) {
            cu_error(0, 0, "invalid argument '%s'", arg);
            return -1;
        }
        sp->type = SPEC_LINE;
        return 0;
    }
}

int main(int argc, char **argv)
{
    int opt;
    const char *file;
    struct spec *specs = NULL;
    size_t nspecs = 0, cap_specs = 0;
    size_t cur = 0;
    size_t si;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "ksf:n:")) != -1) {
        switch (opt) {
        case 'k': keep = 1; break;
        case 's': silent = 1; break;
        case 'f': prefix = optarg; break;
        case 'n': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v < 1 || v > 2147483647LL) {
                cu_error(2, 0, "invalid number of digits '%s'", optarg);
                return 2;
            }
            digits = (int)v;
            break;
        }
        default: return 2;
        }
    }
    if (optind >= argc) {
        cu_error(2, 0, "usage: csplit [-ks] [-f prefix] [-n number] file arg...");
        return 2;
    }
    file = argv[optind++];
    if (optind >= argc) {
        cu_error(1, 0, "missing operand after '%s'", file);
        return 1;
    }
    /* Read input. */
    {
        FILE *f = fopen(file, "rb");
        char *line = NULL;
        size_t lcap = 0;
        ssize_t len;
        size_t cap = 0;
        if (!f) {
            cu_error(1, errno, "%s", file);
            return 1;
        }
        while ((len = getline(&line, &lcap, f)) >= 0) {
            if (nlines == cap) {
                cap = cap ? cap * 2 : 64;
                lines = cu_xrealloc(lines, cap * sizeof *lines);
            }
            lines[nlines] = cu_xmalloc((size_t)len + 1);
            memcpy(lines[nlines], line, (size_t)len);
            lines[nlines][len] = '\0';
            nlines++;
        }
        free(line);
        if (ferror(f)) {
            cu_error(1, errno, "%s", file);
            fclose(f);
            return 1;
        }
        fclose(f);
    }
    /* Parse specs. */
    while (optind < argc) {
        struct spec sp;
        const char *arg = argv[optind++];
        char *argbuf = NULL;
        char *rep = NULL;
        if (parse_spec(arg, &sp) != 0) {
            cleanup();
            return 1;
        }
        /* The repeat count is a separate operand, e.g. "10 {2}". */
        if (optind < argc && argv[optind][0] == '{') {
            rep = argv[optind];
        }
        if (rep) {
            char *endp;
            if (strcmp(rep, "{*}") == 0) {
                sp.star = 1;
                sp.repeat = -1;
                optind++;
            } else if (rep[0] == '{' && isdigit((unsigned char)rep[1])) {
                long long v;
                errno = 0;
                v = strtoll(rep + 1, &endp, 10);
                if (errno == 0 && *endp == '}' && endp[1] == '\0' && v >= 0) {
                    sp.repeat = v;
                    optind++;
                } else {
                    cu_error(0, 0, "invalid repeat '%s'", rep);
                    cleanup();
                    return 1;
                }
            }
        }
        (void)argbuf;
        if (nspecs == cap_specs) {
            cap_specs = cap_specs ? cap_specs * 2 : 16;
            specs = cu_xrealloc(specs, cap_specs * sizeof *specs);
        }
        specs[nspecs++] = sp;
    }
    for (si = 0; si < nspecs; si++) {
        struct spec *sp = &specs[si];
        long long rep;
        int first = 1;
        for (rep = 0; ; rep++) {
            int repeat_mode = !first;
            int fail = 0;
            size_t split = 0;
            if (sp->type == SPEC_LINE) {
                if (!repeat_mode) {
                    if (sp->line < 1 || (unsigned long long)sp->line > (unsigned long long)nlines) {
                        cu_error(0, 0, "line number %lld out of range", sp->line);
                        fail = 1;
                    } else {
                        split = (size_t)(sp->line - 1);
                    }
                } else {
                    unsigned long long ns = (unsigned long long)cur + (unsigned long long)sp->line;
                    if (ns > nlines) {
                        if (sp->star) break;
                        cu_error(0, 0, "line number %lld out of range on repetition %lld", sp->line, rep);
                        fail = 1;
                    } else {
                        split = (size_t)ns;
                    }
                }
                if (!fail) {
                    if (write_range(cur, split) != 0) { status = 1; fail = 1; }
                    else cur = split;
                }
            } else {
                size_t start = (repeat_mode && cur + 1 <= nlines) ? cur + 1 : cur;
                size_t found = nlines;
                size_t k;
                for (k = start; k < nlines; k++) {
                    if (match_line(&sp->re, k)) { found = k; break; }
                }
                if (found == nlines) {
                    if (repeat_mode && sp->star) break;
                    cu_error(0, 0, "no match for '%s'", sp->pattern);
                    if (!(repeat_mode && sp->star)) fail = 1;
                } else {
                    long long sp_ll = (long long)found + sp->offset;
                    if (sp_ll < (long long)cur || sp_ll < 0 || (unsigned long long)sp_ll > nlines) {
                        cu_error(0, 0, "line number out of range");
                        fail = 1;
                    } else {
                        split = (size_t)sp_ll;
                        if (sp->type == SPEC_SLASH) {
                            if (write_range(cur, split) != 0) { status = 1; fail = 1; }
                            else cur = split;
                        } else {
                            cur = split;
                        }
                    }
                }
            }
            if (fail) {
                status = 1;
                cleanup();
                goto done;
            }
            first = 0;
            if (!sp->star && rep >= sp->repeat) break;
            if (sp->star && sp->type == SPEC_LINE && cur >= nlines) break;
        }
    }
    if (write_range(cur, nlines) != 0) status = 1;
done:
    if (status != 0) cleanup();
    for (si = 0; si < nspecs; si++) {
        if (specs[si].has_re) regfree(&specs[si].re);
        free(specs[si].pattern);
        specs[si].pattern = NULL;
    }
    for (si = 0; si < nlines; si++) free(lines[si]);
    free(lines);
    free(specs);
    for (si = 0; si < ncreated; si++) free(created[si]);
    free(created);
    return status;
}
