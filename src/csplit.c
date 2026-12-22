#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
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

struct bline {
    unsigned long long idx;
    char *s;
    size_t len;
};

static char *prefix = "xx";
static int digits = 2;
static int silent;
static int keep;
static int out_index;
static char **created;
static size_t ncreated, cap_created;
static int status;
static const char *input_name;
static const char *suffix_format;
static int elide_empty;

static FILE *in_fp;
static char *readline_buf;
static size_t readcap;
static unsigned long long line_index;
static int in_eof, in_err;

static struct bline *buf;
static size_t buf_cap, buf_head, buf_tail;

static FILE *out_fp;
static char *out_name_cur;
static unsigned long long out_bytes;
static unsigned long long tail_from;
static int fail_no_partial;

static char *out_name(void)
{
    size_t pl = strlen(prefix);
    size_t cap = pl + (size_t)(digits > 20 ? digits : 20) + 2;
    char *name = cu_xmalloc(cap);
    if (suffix_format) snprintf(name, cap, "%s", suffix_format);
    else snprintf(name, cap, "%s%0*d", prefix, digits, out_index);
    if (suffix_format) {
        size_t fl = strlen(suffix_format);
        size_t need = strlen(prefix) + fl + 32;
        char *fmt = cu_xmalloc(need);
        char *full = cu_xmalloc(need + 32 + strlen(prefix) + 1);
        snprintf(fmt, need, "%s%s", prefix, suffix_format);
        snprintf(full, need + 32, fmt, out_index);
        free(fmt);
        free(name);
        return full;
    }
    return name;
}

static int out_start(void)
{
    if (out_fp) return 0;
    out_name_cur = out_name();
    out_fp = fopen(out_name_cur, "wb");
    if (!out_fp) {
        cu_error(0, errno, "cannot create '%s'", out_name_cur);
        free(out_name_cur);
        out_name_cur = NULL;
        return -1;
    }
    out_bytes = 0;
    return 0;
}

static int out_write(const char *s, size_t len)
{
    if (len == 0) return 0;
    if (out_start() != 0) return -1;
    if (fwrite(s, 1, len, out_fp) != len) {
        cu_error(0, errno, "write error on '%s'", out_name_cur);
        return -1;
    }
    out_bytes += len;
    return 0;
}

static int out_finish(void)
{
    char *name;
    FILE *f;
    if (!out_fp) {
        if (elide_empty) return 0;
        if (out_start() != 0) return -1;
    }
    name = out_name_cur;
    f = out_fp;
    out_fp = NULL;
    out_name_cur = NULL;
    if (fclose(f) != 0) {
        cu_error(0, errno, "error closing '%s'", name);
        free(name);
        return -1;
    }
    if (ncreated == cap_created) {
        cap_created = cap_created ? cap_created * 2 : 16;
        created = cu_xrealloc(created, cap_created * sizeof *created);
    }
    created[ncreated++] = name;
    if (!silent) printf("%llu\n", out_bytes);
    out_index++;
    return 0;
}

static void out_abort(void)
{
    if (out_fp) { fclose(out_fp); out_fp = NULL; }
    if (out_name_cur) {
        unlink(out_name_cur);
        free(out_name_cur);
        out_name_cur = NULL;
    }
}

static void cleanup(void)
{
    size_t i;
    if (keep) return;
    for (i = 0; i < ncreated; i++) unlink(created[i]);
}

static int read_more(void)
{
    ssize_t len;
    char *copy;
    if (in_eof) return 0;
    len = getline(&readline_buf, &readcap, in_fp);
    if (len < 0) {
        if (ferror(in_fp)) { in_err = 1; return -1; }
        in_eof = 1;
        return 0;
    }
    copy = cu_xmalloc((size_t)len + 1);
    memcpy(copy, readline_buf, (size_t)len);
    copy[len] = '\0';
    if (buf_tail == buf_cap) {
        if (buf_head > 0 && buf_head * 2 >= buf_cap) {
            memmove(buf, buf + buf_head, (buf_tail - buf_head) * sizeof *buf);
            buf_tail -= buf_head;
            buf_head = 0;
        } else {
            buf_cap = buf_cap ? buf_cap * 2 : 256;
            buf = cu_xrealloc(buf, buf_cap * sizeof *buf);
        }
    }
    buf[buf_tail].idx = line_index++;
    buf[buf_tail].s = copy;
    buf[buf_tail].len = (size_t)len;
    buf_tail++;
    return 1;
}

static void purge_before(unsigned long long idx)
{
    while (buf_head < buf_tail && buf[buf_head].idx < idx) {
        free(buf[buf_head].s);
        buf_head++;
    }
    if (buf_head == buf_tail) {
        buf_head = buf_tail = 0;
    } else if (buf_head > 1024 && buf_head * 2 >= buf_cap) {
        memmove(buf, buf + buf_head, (buf_tail - buf_head) * sizeof *buf);
        buf_tail -= buf_head;
        buf_head = 0;
    }
}

static struct bline *get_line(unsigned long long idx)
{
    unsigned long long base;
    while (line_index <= idx) {
        int r = read_more();
        if (r < 0) return NULL;
        if (r == 0) return NULL;
    }
    if (buf_head == buf_tail) return NULL;
    base = buf[buf_head].idx;
    if (idx < base) return NULL;
    return &buf[buf_head + (size_t)(idx - base)];
}

static int ensure_lines(unsigned long long n)
{
    while (line_index < n) {
        int r = read_more();
        if (r < 0) return -1;
        if (r == 0) break;
    }
    return line_index >= n ? 0 : -1;
}

static int report_read_error(void)
{
    if (in_err) {
        cu_error(0, errno, "%s", input_name);
        in_err = 0;
        return -1;
    }
    return 0;
}

static int emit_range(unsigned long long from, unsigned long long to)
{
    unsigned long long i;
    for (i = from; i < to; i++) {
        struct bline *b = get_line(i);
        if (!b) {
            if (report_read_error() != 0) return -1;
            cu_error(0, 0, "line number out of range");
            return -1;
        }
        if (out_write(b->s, b->len) != 0) return -1;
    }
    if (from < to) purge_before(to);
    if (out_finish() != 0) return -1;
    return 0;
}

static int match_line(regex_t *re, struct bline *b)
{
    char *s = b->s;
    size_t len = b->len;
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

/* Process one pattern spec, including its repeat count. On success, returns
   0. Sets *final_done if the trailing range was already finalized (wildcard
   repeat that reached end of input). */
static int process_regex(struct spec *sp, unsigned long long *curp,
                         int is_last, int *final_done)
{
    int first = 1;
    long long rep;
    unsigned long long K = 0;
    if (sp->offset < 0)
        K = (unsigned long long)(-(sp->offset + 1)) + 1;
    for (rep = 0; ; rep++) {
        int repeat_mode = !first;
        unsigned long long cur = *curp;
        unsigned long long start = repeat_mode ? cur + 1 : cur;
        unsigned long long frontier = cur;
        unsigned long long k = start;
        unsigned long long found = ULLONG_MAX;
        int flush_ok = (sp->type == SPEC_SLASH) && !(sp->star && !is_last);
        tail_from = cur;

        if (repeat_mode && cur == ULLONG_MAX) break;
        for (;;) {
            struct bline *b = get_line(k);
            unsigned long long threshold;
            if (!b) {
                if (report_read_error() != 0) return -1;
                break;
            }
            threshold = (k > K) ? k - K : 0;
            if (flush_ok && threshold > frontier) {
                unsigned long long idx;
                for (idx = frontier; idx < threshold; idx++) {
                    struct bline *bb = get_line(idx);
                    if (!bb) {
                        if (report_read_error() != 0) return -1;
                        return -1;
                    }
                    if (out_write(bb->s, bb->len) != 0) return -1;
                }
                purge_before(threshold);
                frontier = threshold;
                tail_from = frontier;
            }
            if (match_line(&sp->re, b)) { found = k; break; }
            k++;
        }
        if (found == ULLONG_MAX) {
            if (sp->star) {
                if (is_last && out_fp) {
                    /* Finish the trailing range that was partially streamed. */
                    for (;;) {
                        struct bline *b = get_line(frontier);
                        if (!b) {
                            if (report_read_error() != 0) return -1;
                            break;
                        }
                        if (out_write(b->s, b->len) != 0) return -1;
                        frontier++;
                        purge_before(frontier);
                    }
                    if (out_finish() != 0) return -1;
                    *curp = frontier;
                    tail_from = frontier;
                    *final_done = 1;
                }
                break;
            }
            cu_error(0, 0, "no match for '%s'", sp->pattern);
            return -1;
        } else {
            unsigned long long split;
            if (sp->offset < 0) {
                if (found < K) {
                    cu_error(0, 0, "line number out of range");
                    return -1;
                }
                split = found - K;
            } else {
                if ((unsigned long long)sp->offset > ULLONG_MAX - found) {
                    cu_error(0, 0, "line number out of range");
                    return -1;
                }
                split = found + (unsigned long long)sp->offset;
            }
            if (split < cur) {
                cu_error(0, 0, "line number out of range");
                return -1;
            }
            if (sp->offset >= 0) {
                unsigned long long idx;
                if (ensure_lines(split) != 0) {
                    if (report_read_error() != 0) return -1;
                    cu_error(0, 0, "line number out of range");
                    return -1;
                }
                for (idx = frontier; idx < split; idx++) {
                    struct bline *bb = get_line(idx);
                    if (!bb) return -1;
                    if (sp->type == SPEC_SLASH) {
                        if (out_write(bb->s, bb->len) != 0) return -1;
                    }
                }
                if (split > frontier) purge_before(split);
                frontier = split;
                tail_from = split;
            } else if (frontier > split) {
                cu_error(0, 0, "line number out of range");
                return -1;
            }
            if (sp->type == SPEC_SLASH) {
                if (out_finish() != 0) return -1;
                *curp = split;
                tail_from = split;
            } else {
                *curp = split;
                if (split > frontier) purge_before(split);
                frontier = split;
                tail_from = split;
            }
            first = 0;
            if (!sp->star && rep >= sp->repeat) break;
            if (sp->star && sp->type == SPEC_LINE) break;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt;
    const char *file;
    struct spec *specs = NULL;
    size_t nspecs = 0, cap_specs = 0;
    size_t si;
    unsigned long long cur = 0;
    int final_done = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "ksf:n:b:z")) != -1) {
        switch (opt) {
        case 'k': keep = 1; break;
        case 's': silent = 1; break;
        case 'b': suffix_format = optarg; break;
        case 'z': elide_empty = 1; break;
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
    input_name = file;
    if (optind >= argc) {
        cu_error(1, 0, "missing operand after '%s'", file);
        return 1;
    }
    in_fp = fopen(file, "rb");
    if (!in_fp) {
        cu_error(1, errno, "%s", file);
        return 1;
    }
    /* Parse specs. */
    while (optind < argc) {
        struct spec sp;
        const char *arg = argv[optind++];
        char *rep = NULL;
        if (parse_spec(arg, &sp) != 0) {
            fclose(in_fp);
            return 1;
        }
        if (optind < argc && argv[optind][0] == '{') rep = argv[optind];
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
                    fclose(in_fp);
                    return 1;
                }
            }
        }
        if (nspecs == cap_specs) {
            cap_specs = cap_specs ? cap_specs * 2 : 16;
            specs = cu_xrealloc(specs, cap_specs * sizeof *specs);
        }
        specs[nspecs++] = sp;
    }
    for (si = 0; si < nspecs; si++) {
        struct spec *sp = &specs[si];
        fail_no_partial = (sp->type == SPEC_PERCENT);
        if (sp->type == SPEC_LINE) {
            int first = 1;
            long long rep;
            tail_from = cur;
            for (rep = 0; ; rep++) {
                int repeat_mode = !first;
                unsigned long long split;
                if (!repeat_mode) {
                    if (sp->line < 1) {
                        cu_error(0, 0, "line number %lld out of range", sp->line);
                        status = 1;
                        goto done;
                    }
                    split = (unsigned long long)(sp->line - 1);
                    if (ensure_lines(split + 1) != 0) {
                        if (report_read_error() != 0) { status = 1; goto done; }
                        cu_error(0, 0, "line number %lld out of range", sp->line);
                        status = 1;
                        goto done;
                    }
                } else {
                    if ((unsigned long long)sp->line > ULLONG_MAX - cur) {
                        cu_error(0, 0, "line number %lld out of range on repetition %lld", sp->line, rep);
                        status = 1;
                        goto done;
                    }
                    split = cur + (unsigned long long)sp->line;
                    if (ensure_lines(split) != 0) {
                        if (report_read_error() != 0) { status = 1; goto done; }
                        cu_error(0, 0, "line number %lld out of range on repetition %lld", sp->line, rep);
                        status = 1;
                        goto done;
                    }
                }
                if (emit_range(cur, split) != 0) {
                    status = 1;
                    goto done;
                }
                cur = split;
                tail_from = cur;
                first = 0;
                if (!sp->star && rep >= sp->repeat) break;
            }
        } else {
            int last = (si + 1 == nspecs) || sp->star;
            if (process_regex(sp, &cur, last, &final_done) != 0) {
                status = 1;
                goto done;
            }
            if (sp->star) break;
        }
    }
    if (!final_done) {
        if (out_start() != 0) { status = 1; goto done; }
        for (;;) {
            struct bline *b = get_line(cur);
            if (!b) {
                if (report_read_error() != 0) { status = 1; goto done; }
                break;
            }
            if (out_write(b->s, b->len) != 0) { status = 1; goto done; }
            purge_before(cur + 1);
            cur++;
        }
        if (out_finish() != 0) { status = 1; goto done; }
    }
done:
    if (status != 0) {
        if (keep) {
            if (fail_no_partial) {
                out_abort();
            } else if (out_start() != 0) {
                status = 1;
            } else {
                for (;;) {
                    struct bline *b = get_line(tail_from);
                    if (!b) {
                        if (report_read_error() != 0) { status = 1; break; }
                        break;
                    }
                    if (out_write(b->s, b->len) != 0) { status = 1; break; }
                    tail_from++;
                    purge_before(tail_from);
                }
                if (status == 0 || out_fp) {
                    if (out_finish() != 0) status = 1;
                }
            }
        } else {
            out_abort();
            cleanup();
        }
    }
    for (si = 0; si < nspecs; si++) {
        if (specs[si].has_re) regfree(&specs[si].re);
        free(specs[si].pattern);
        specs[si].pattern = NULL;
    }
    for (si = buf_head; si < buf_tail; si++) free(buf[si].s);
    free(buf);
    free(readline_buf);
    free(specs);
    for (si = 0; si < ncreated; si++) free(created[si]);
    free(created);
    if (in_fp) fclose(in_fp);
    return status;
}
