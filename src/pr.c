#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct linebuf {
    char **lines;
    size_t n, cap;
};

static int expand_on, intab_on;
static char expand_char = '\t', intab_char = '\t';
static int expand_gap = 8, intab_gap = 8;
static int show_ctrl, show_nonprint;

struct obuf {
    char *s;
    size_t n, cap;
};

static void ob_reserve(struct obuf *b, size_t extra)
{
    size_t need = b->n + extra + 1;
    if (need < b->n) cu_error(0, ENOMEM, "line too long");
    if (need <= b->cap) return;
    {
        size_t ncap = b->cap ? b->cap : 64;
        while (ncap < need) {
            if (ncap > ((size_t)-1) / 2) { ncap = need; break; }
            ncap *= 2;
        }
        b->s = cu_xrealloc(b->s, ncap);
        b->cap = ncap;
    }
}

static void ob_putc(struct obuf *b, char c)
{
    ob_reserve(b, 1);
    b->s[b->n++] = c;
}

/* Transform a line according to -e (expand tabs) and -i (compress spaces). */
static char *transform_line(const char *s, size_t len)
{
    struct obuf out;
    size_t i;
    memset(&out, 0, sizeof out);
    if (expand_on) {
        size_t col = 0;
        for (i = 0; i < len; i++) {
            if (s[i] == expand_char) {
                size_t next = (col / (size_t)expand_gap + 1) * (size_t)expand_gap;
                if (next < col) next = (size_t)-1;
                while (col < next) { ob_putc(&out, ' '); col++; if (col == (size_t)-1) break; }
            } else {
                ob_putc(&out, s[i]);
                col++;
            }
        }
    } else {
        ob_reserve(&out, len);
        memcpy(out.s, s, len);
        out.n = len;
    }
    if (intab_on) {
        char *tmp = out.s;
        size_t n = out.n;
        size_t r = 0, col = 0;
        struct obuf o2;
        memset(&o2, 0, sizeof o2);
        while (r < n) {
            if (tmp[r] == ' ') {
                size_t run = 0;
                while (r + run < n && tmp[r + run] == ' ') run++;
                r += run;
                while (run > 0) {
                    size_t next = (col / (size_t)intab_gap + 1) * (size_t)intab_gap;
                    size_t need = next - col;
                    if (need <= run) {
                        ob_putc(&o2, intab_char);
                        run -= need;
                        col += need;
                    } else {
                        ob_putc(&o2, ' ');
                        run--;
                        col++;
                    }
                }
            } else {
                ob_putc(&o2, tmp[r++]);
                col++;
            }
        }
        free(tmp);
        out = o2;
    }
    if (show_ctrl || show_nonprint) {
        struct obuf eo;
        size_t k;
        memset(&eo, 0, sizeof eo);
        for (k = 0; k < out.n; k++) {
            unsigned char c = (unsigned char)out.s[k];
            if (c < 0x20 || c == 0x7f) {
                if (show_nonprint) {
                    char oct[5];
                    snprintf(oct, sizeof oct, "\\%03o", c);
                    ob_reserve(&eo, 4);
                    memcpy(eo.s + eo.n, oct, 4);
                    eo.n += 4;
                } else if (c == 0x7f) {
                    ob_putc(&eo, '^');
                    ob_putc(&eo, '?');
                } else {
                    ob_putc(&eo, '^');
                    ob_putc(&eo, (char)(c + 64));
                }
            } else {
                ob_putc(&eo, (char)c);
            }
        }
        eo.s[eo.n] = '\0';
        free(out.s);
        out = eo;
    }
    ob_reserve(&out, 0);
    out.s[out.n] = '\0';
    return out.s;
}

static void lb_add(struct linebuf *lb, const char *s, size_t len)
{
    char *p;
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) len--;
    p = transform_line(s, len);
    if (lb->n == lb->cap) {
        lb->cap = lb->cap ? lb->cap * 2 : 128;
        lb->lines = cu_xrealloc(lb->lines, lb->cap * sizeof *lb->lines);
    }
    lb->lines[lb->n++] = p;
}

static int read_stream(FILE *f, struct linebuf *lb)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    while ((len = getline(&line, &cap, f)) >= 0) lb_add(lb, line, (size_t)len);
    free(line);
    return ferror(f) ? -1 : 0;
}

int main(int argc, char **argv)
{
    int i;
    int across = 0, double_space = 0, form_feed = 0, no_header = 0, merge = 0;
    int numbering = 0, col_sep_mode = 0, ignore_open = 0;
    int join_lines = 0;
    int num_width = 5;
    char num_sep = '\t', col_sep = '\t';
    const char *sep_string = " ";
    const char *date_format = NULL;
    long first_line_num = 0;
    long lines_per_page = 66, width = 72;
    long offset = 0;
    int columns = 1;
    long start_page = 1, stop_page = 2147483647L;
    const char *header = NULL;
    const char **files = NULL;
    int nfiles = 0;
    int first_operand = 1;
    struct linebuf stream;
    char datebuf[64];
    time_t now;
    struct tm *tm;
    int status = 0;
    int posix;

    cu_init(argv[0]);
    posix = strcmp(cu_profile_name(), "posix") == 0;
    memset(&stream, 0, sizeof stream);
    files = cu_xmalloc((size_t)argc * sizeof *files);
    for (i = 1; i < argc; i++) {
        char *arg = argv[i];
        if (strcmp(arg, "--") == 0) {
            i++;
            while (i < argc) { files[nfiles++] = argv[i++]; first_operand = 0; }
            break;
        }
        if (first_operand && arg[0] == '+' && isdigit((unsigned char)arg[1])) {
            char *ep;
            long v = strtol(arg + 1, &ep, 10);
            if (*ep == '\0' && v >= 1) { start_page = v; i++; continue; }
            if (*ep == ':' && ep[1] != '\0') {
                long v2 = strtol(ep + 1, &ep, 10);
                if (*ep == '\0' && v >= 1 && v2 >= v) { start_page = v; stop_page = v2; i++; continue; }
            }
        }
        if (arg[0] == '-' && arg[1] == '-' && arg[2] != '\0') {
            const char *name = arg + 2, *eq = strchr(name, '=');
            if (posix) {
                cu_error(2, 0, "unrecognized option '%s'", arg);
                return 2;
            }
            size_t nl = eq ? (size_t)(eq - name) : strlen(name);
            const char *val = eq ? eq + 1 : NULL;
            #define PR_VAL() (val ? val : (i + 1 < argc ? argv[++i] : NULL))
            if (nl == 6 && strncmp(name, "across", 6) == 0) across = 1;
            else if (nl == 7 && strncmp(name, "columns", 7) == 0) {
                const char *v = PR_VAL();
                if (!v) { cu_error(2, 0, "option '--columns' requires an argument"); return 2; }
                columns = (int)strtol(v, NULL, 10);
            } else if (nl == 11 && strncmp(name, "date-format", 11) == 0) {
                date_format = PR_VAL();
                if (!date_format) { cu_error(2, 0, "option '--date-format' requires an argument"); return 2; }
            } else if (nl == 12 && strncmp(name, "double-space", 12) == 0) double_space = 1;
            else if (nl == 11 && strncmp(name, "expand-tabs", 11) == 0) {
                expand_on = 1;
                if (val && val[0] && !isdigit((unsigned char)val[0])) expand_char = val[0];
                if (val && val[0] && isdigit((unsigned char)val[0])) expand_gap = (int)strtol(val, NULL, 10);
            } else if (nl == 17 && strncmp(name, "first-line-number", 17) == 0) {
                const char *v = PR_VAL();
                if (!v) { cu_error(2, 0, "option '--first-line-number' requires an argument"); return 2; }
                first_line_num = strtol(v, NULL, 10);
            } else if (nl == 9 && strncmp(name, "form-feed", 9) == 0) form_feed = 1;
            else if (nl == 6 && strncmp(name, "header", 6) == 0) header = PR_VAL();
            else if (nl == 6 && strncmp(name, "indent", 6) == 0) {
                const char *v = PR_VAL(); if (v) offset = strtol(v, NULL, 10);
            } else if (nl == 10 && strncmp(name, "join-lines", 10) == 0) join_lines = 1;
            else if (nl == 6 && strncmp(name, "length", 6) == 0) {
                const char *v = PR_VAL(); if (v) lines_per_page = strtol(v, NULL, 10);
                if (lines_per_page <= 10) no_header = 1;
            } else if (nl == 5 && strncmp(name, "merge", 5) == 0) merge = 1;
            else if (nl == 16 && strncmp(name, "no-file-warnings", 16) == 0) ignore_open = 1;
            else if (nl == 12 && strncmp(name, "number-lines", 12) == 0) {
                numbering = 1;
                if (val && val[0] && !isdigit((unsigned char)val[0])) num_sep = *val++;
                if (val && val[0]) num_width = (int)strtol(val, NULL, 10);
            } else if (nl == 11 && strncmp(name, "omit-header", 11) == 0) no_header = 1;
            else if (nl == 15 && strncmp(name, "omit-pagination", 15) == 0) no_header = 1;
            else if (nl == 11 && strncmp(name, "output-tabs", 11) == 0) {
                intab_on = 1;
                if (val && val[0] && !isdigit((unsigned char)val[0])) intab_char = val[0];
                if (val && val[0] && isdigit((unsigned char)val[0])) intab_gap = (int)strtol(val, NULL, 10);
            } else if (nl == 5 && strncmp(name, "pages", 5) == 0) {
                const char *v = PR_VAL();
                char *ep;
                if (!v) { cu_error(2, 0, "option '--pages' requires an argument"); return 2; }
                start_page = strtol(v, &ep, 10);
                if (*ep == ':') stop_page = strtol(ep + 1, NULL, 10);
            } else if (nl == 10 && strncmp(name, "page-width", 10) == 0) {
                const char *v = PR_VAL(); if (v) width = strtol(v, NULL, 10);
            } else if (nl == 9 && strncmp(name, "separator", 9) == 0) {
                col_sep_mode = 1;
                col_sep = (val && val[0]) ? val[0] : '\t';
            } else if (nl == 10 && strncmp(name, "sep-string", 10) == 0) {
                col_sep_mode = 2;
                sep_string = (val && *val) ? val : " ";
            } else if (nl == 18 && strncmp(name, "show-control-chars", 18) == 0) show_ctrl = 1;
            else if (nl == 16 && strncmp(name, "show-nonprinting", 16) == 0) show_nonprint = 1;
            else if (nl == 5 && strncmp(name, "width", 5) == 0) {
                const char *v = PR_VAL(); if (v) width = strtol(v, NULL, 10);
            } else {
                cu_error(2, 0, "unrecognized option '--%.*s'", (int)nl, name);
                return 2;
            }
            #undef PR_VAL
            continue;
        }
        if (arg[0] == '-' && arg[1] != '\0') {
            char *p = arg + 1;
            if (isdigit((unsigned char)*p)) {
                char *ep;
                long v = strtol(p, &ep, 10);
                if (*ep == '\0' && v >= 1 && v <= 2147483647L) { columns = (int)v; continue; }
            }
            while (*p) {
                char c = *p++;
                if (posix && strchr("cvJSDNWT", c)) {
                    cu_error(2, 0, "invalid option -- '%c'", c);
                    return 2;
                }
                switch (c) {
                case 'a': across = 1; break;
                case 'd': double_space = 1; break;
                case 'f': case 'F': form_feed = 1; break;
                case 'r': ignore_open = 1; break;
                case 't': case 'T': no_header = 1; break;
                case 'm': merge = 1; break;
                case 'c': show_ctrl = 1; break;
                case 'v': show_nonprint = 1; break;
                case 'J': join_lines = 1; break;
                case 'S':
                    col_sep_mode = 2;
                    sep_string = *p ? p : " ";
                    p += strlen(p);
                    break;
                case 'h': case 'l': case 'o': case 'w': case 'D': case 'N': case 'W': {
                    const char *val;
                    if (*p) { val = p; p += strlen(p); }
                    else if (i + 1 < argc) val = argv[++i];
                    else { cu_error(2, 0, "option -%c requires an argument", c); return 2; }
                    if (c == 'h') header = val;
                    else if (c == 'D') date_format = val;
                    else {
                        char *ep;
                        long v = strtol(val, &ep, 10);
                        if (*ep != '\0' || v < 0 || v > 2147483647L) { cu_error(2, 0, "invalid number '%s'", val); return 2; }
                        if (c == 'l') { lines_per_page = v; if (v <= 10) no_header = 1; }
                        else if (c == 'o') offset = v;
                        else if (c == 'N') first_line_num = v;
                        else width = v;
                    }
                    break;
                }
                case 'n':
                    numbering = 1;
                    num_sep = '\t';
                    num_width = 5;
                    if (*p && !isdigit((unsigned char)*p)) num_sep = *p++;
                    if (*p && isdigit((unsigned char)*p)) {
                        char *ep;
                        long v = strtol(p, &ep, 10);
                        if (*ep != '\0' || v < 1 || v > 2147483647L) {
                            cu_error(2, 0, "invalid number width '%s'", p);
                            return 2;
                        }
                        num_width = (int)v;
                        p = ep;
                    }
                    break;
                case 's':
                    col_sep_mode = 1;
                    if (*p) { col_sep = *p++; }
                    else col_sep = '\t';
                    p += strlen(p);
                    break;
                case 'e': case 'i': {
                    char *ch = (c == 'e') ? &expand_char : &intab_char;
                    int *gap = (c == 'e') ? &expand_gap : &intab_gap;
                    if (c == 'e') expand_on = 1; else intab_on = 1;
                    if (*p && !isdigit((unsigned char)*p)) {
                        *ch = *p++;
                    }
                    if (*p && isdigit((unsigned char)*p)) {
                        char *ep;
                        long v = strtol(p, &ep, 10);
                        if (*ep != '\0' || v < 1 || v > 2147483647L) {
                            cu_error(2, 0, "invalid tab width '%s'", p);
                            return 2;
                        }
                        *gap = (int)v;
                        p = ep;
                    }
                    break;
                }
                default:
                    cu_error(2, 0, "invalid option -- '%c'", c);
                    return 2;
                }
            }
            continue;
        }
        files[nfiles++] = arg;
        first_operand = 0;
    }
    if (nfiles == 0 && !merge) files[nfiles++] = "-";
    if (merge && nfiles == 0) files[nfiles++] = "-";
    if (header == NULL) header = (nfiles > 0 && strcmp(files[0], "-") != 0) ? files[0] : "";
    if (lines_per_page <= 0) { cu_error(2, 0, "invalid page length"); return 2; }
    if (width <= 0) { cu_error(2, 0, "invalid page width"); return 2; }

    now = time(NULL);
    tm = localtime(&now);
    if (tm) strftime(datebuf, sizeof datebuf, date_format ? date_format : "%Y-%m-%d %H:%M", tm);
    else strcpy(datebuf, "");
    (void)join_lines;

    if (merge) {
        struct linebuf *cols = cu_xmalloc((size_t)nfiles * sizeof *cols);
        size_t maxrows = 0, r;
        int c;
        memset(cols, 0, (size_t)nfiles * sizeof *cols);
        for (c = 0; c < nfiles; c++) {
            FILE *f;
            if (strcmp(files[c], "-") == 0) f = stdin;
            else {
                f = fopen(files[c], "r");
                if (!f) {
                    if (!ignore_open) { cu_error(0, errno, "%s", files[c]); status = 1; }
                    continue;
                }
            }
            if (read_stream(f, &cols[c]) != 0 && !ignore_open) { cu_error(0, errno, "read error"); status = 1; }
            if (f != stdin) fclose(f);
            if (cols[c].n > maxrows) maxrows = cols[c].n;
        }
        {
            int cols_per_page = nfiles;
            int header_lines = no_header ? 0 : 10;
            long body = lines_per_page - header_lines;
            long rows_per_page;
            int line_no;
            int page = 1;
            if (body < 1) body = 1;
            rows_per_page = double_space ? body / 2 : body;
            if (rows_per_page < 1) rows_per_page = 1;
            {
                size_t row = 0;
                while (row < maxrows) {
                    int k;
                    size_t rend = row + (size_t)rows_per_page;
                    if (rend > maxrows) rend = maxrows;
                    if (page >= start_page && page <= stop_page) {
                        if (!no_header) {
                            printf("\n\n%s %s Page %d\n\n\n", datebuf, header, page);
                        }
                        line_no = (page == start_page && first_line_num) ? (int)first_line_num : 1;
                        for (r = row; r < rend; r++) {
                            /* compute column width */
                            long usable = width - offset;
                            long cw = usable / (cols_per_page > 0 ? cols_per_page : 1);
                            if (cw < 1) cw = 1;
                            if (offset > 0) printf("%*s", (int)offset, "");
                            if (numbering) printf("%*d%c", num_width, line_no++, num_sep);
                            for (k = 0; k < cols_per_page; k++) {
                                const char *s = (r < cols[k].n) ? cols[k].lines[r] : "";
                                long slen = (long)strlen(s);
                                long show = slen < cw ? slen : cw;
                                fwrite(s, 1, (size_t)show, stdout);
                                if (k + 1 < cols_per_page) {
                                    if (col_sep_mode == 2) {
                                        long pad = cw - show - (long)strlen(sep_string);
                                        while (pad-- > 0) putchar(' ');
                                        fputs(sep_string, stdout);
                                    } else if (col_sep_mode) putchar(col_sep);
                                    else {
                                        long pad = cw - show;
                                        while (pad-- > 0) putchar(' ');
                                    }
                                }
                            }
                            putchar('\n');
                            if (double_space) putchar('\n');
                        }
                        if (form_feed && !no_header) putchar('\f');
                        else if (!no_header) {
                            long used = (long)(rend - row) * (double_space ? 2 : 1);
                            long total = body;
                            while (used++ < total) putchar('\n');
                        }
                    }
                    row = rend;
                    page++;
                }
            }
        }
        for (c = 0; c < nfiles; c++) {
            size_t k;
            for (k = 0; k < cols[c].n; k++) free(cols[c].lines[k]);
            free(cols[c].lines);
        }
        free(cols);
        free(files);
        if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
        return status;
    }

    for (i = 0; i < nfiles; i++) {
        FILE *f;
        if (strcmp(files[i], "-") == 0) f = stdin;
        else {
            f = fopen(files[i], "r");
            if (!f) {
                if (!ignore_open) { cu_error(0, errno, "%s", files[i]); status = 1; }
                continue;
            }
        }
        if (read_stream(f, &stream) != 0 && !ignore_open) { cu_error(0, errno, "read error"); status = 1; }
        if (f != stdin) fclose(f);
    }

    {
        size_t n = stream.n;
        size_t rows = (columns > 1) ? ((n + (size_t)columns - 1) / (size_t)columns) : n;
        long header_lines = no_header ? 0 : 10;
        long body = lines_per_page - header_lines;
        long rows_per_page;
        int line_no_width = numbering ? num_width + 1 : 0;
        long usable = width - offset - line_no_width;
        long colwidth;
        size_t row = 0;
        int page = 1;
        if (columns < 1) columns = 1;
        if (body < 1) body = 1;
        rows_per_page = double_space ? body / 2 : body;
        if (rows_per_page < 1) rows_per_page = 1;
        colwidth = usable / columns;
        if (colwidth < 1) colwidth = 1;
        while (row < rows) {
            size_t rend = row + (size_t)rows_per_page;
            size_t r;
            int line_no;
            if (rend > rows) rend = rows;
            if (page >= start_page && page <= stop_page) {
                if (!no_header) printf("\n\n%s %s Page %d\n\n\n", datebuf, header, page);
                line_no = (page == start_page && first_line_num) ? (int)first_line_num : 1;
                for (r = row; r < rend; r++) {
                    int c;
                    if (offset > 0) printf("%*s", (int)offset, "");
                    if (numbering) printf("%*d%c", num_width, line_no++, num_sep);
                    for (c = 0; c < columns; c++) {
                        size_t idx = across ? r * (size_t)columns + (size_t)c
                                            : (size_t)c * rows + r;
                        const char *s = idx < n ? stream.lines[idx] : "";
                        long slen = (long)strlen(s);
                        long show = slen < colwidth ? slen : colwidth;
                        fwrite(s, 1, (size_t)show, stdout);
                        if (c + 1 < columns) {
                            if (col_sep_mode == 2) {
                                long pad = colwidth - show - (long)strlen(sep_string);
                                while (pad-- > 0) putchar(' ');
                                fputs(sep_string, stdout);
                            } else if (col_sep_mode) putchar(col_sep);
                            else {
                                long pad = colwidth - show;
                                while (pad-- > 0) putchar(' ');
                            }
                        }
                    }
                    putchar('\n');
                    if (double_space) putchar('\n');
                }
                if (form_feed && !no_header) putchar('\f');
                else if (!no_header) {
                    long used = (long)(rend - row) * (double_space ? 2 : 1);
                    while (used++ < body) putchar('\n');
                }
            }
            row = rend;
            page++;
        }
        if (stream.n == 0 && start_page == 1 && !no_header && 0) {
            /* empty input prints no pages, like GNU pr */
        }
    }
    for (i = 0; i < (int)stream.n; i++) free(stream.lines[i]);
    free(stream.lines);
    free(files);
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
