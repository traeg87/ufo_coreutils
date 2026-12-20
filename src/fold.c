#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fold_opt_b, fold_opt_s;
static long long fold_width = 80;

/* Advance column for character c. Returns new column. */
static long long advance_col(long long col, unsigned char c)
{
    if (fold_opt_b) return col + 1;
    if (c == '\t') return col + (8 - (col % 8));
    if (c == '\b') return col > 0 ? col - 1 : 0;
    if (c == '\r') return 0;
    return col + 1;
}

static int process_line(const char *line, ssize_t len, long long *col)
{
    ssize_t body = len;
    int has_nl = (len > 0 && line[len - 1] == '\n');
    if (has_nl) body = len - 1;
    if (body == 0) {
        if (has_nl) putchar('\n');
        *col = 0;
        return 0;
    }
    {
        ssize_t i = 0;
        while (i < body) {
            ssize_t j = i, last_blank = -1;
            long long c = *col;
            while (j < body) {
                long long nc = advance_col(c, (unsigned char)line[j]);
                if (nc > fold_width && j > i) break;
                if (nc > fold_width && j == i) {
                    /* Single character does not fit; still place it on a line. */
                    c = nc;
                    j++;
                    break;
                }
                c = nc;
                if (line[j] == ' ' || line[j] == '\t') last_blank = j;
                j++;
            }
            if (j >= body) {
                if (fwrite(line + i, 1, (size_t)(body - i), stdout) != (size_t)(body - i))
                    return -1;
                if (has_nl) putchar('\n');
                *col = 0;
                return 0;
            }
            if (fold_opt_s && last_blank > i) {
                size_t n = (size_t)(last_blank - i + 1);
                if (fwrite(line + i, 1, n, stdout) != n) return -1;
                putchar('\n');
                i = last_blank + 1;
            } else if (j > i) {
                if (fwrite(line + i, 1, (size_t)(j - i), stdout) != (size_t)(j - i)) return -1;
                putchar('\n');
                i = j;
            } else {
                putchar(line[j]);
                putchar('\n');
                i = j + 1;
            }
            *col = 0;
        }
        if (has_nl) putchar('\n');
        *col = 0;
    }
    return 0;
}

static int fold_stream(FILE *fp, const char *name, long long *col)
{
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    int status = 0;

    while ((len = getline(&line, &cap, fp)) >= 0) {
        if (process_line(line, len, col) != 0) {
            cu_error(0, errno, "write error");
            free(line);
            return 1;
        }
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
    long long col = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "bsw:")) != -1) {
        switch (opt) {
        case 'b': fold_opt_b = 1; break;
        case 's': fold_opt_s = 1; break;
        case 'w': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v < 1) {
                cu_error(2, 0, "invalid width '%s'", optarg);
                return 2;
            }
            fold_width = v;
            break;
        }
        default: return 2;
        }
    }
    if (optind == argc) {
        status = fold_stream(stdin, "standard input", &col);
    } else {
        for (i = optind; i < argc; i++) {
            FILE *fp;
            if (strcmp(argv[i], "-") == 0) fp = stdin;
            else {
                fp = fopen(argv[i], "r");
                if (!fp) {
                    cu_error(0, errno, "%s", argv[i]);
                    status = 1;
                    continue;
                }
            }
            if (fold_stream(fp, argv[i], &col) != 0) status = 1;
            if (fp != stdin) fclose(fp);
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
