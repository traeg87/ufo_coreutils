#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct cell {
    char *seq;
    size_t n;
};

static void cell_add(struct cell *c, char ch, int no_bs)
{
    if (no_bs) {
        c->seq = cu_xrealloc(c->seq, 2);
        c->seq[0] = ch;
        c->seq[1] = '\0';
        c->n = 1;
        return;
    }
    c->seq = cu_xrealloc(c->seq, c->n + 2);
    c->seq[c->n++] = ch;
    c->seq[c->n] = '\0';
}

static void line_grow(struct cell **cells, size_t *cap, size_t need)
{
    if (need <= *cap) return;
    size_t nc = *cap ? *cap * 2 : 128;
    while (nc < need) nc *= 2;
    *cells = cu_xrealloc(*cells, nc * sizeof **cells);
    memset(*cells + *cap, 0, (nc - *cap) * sizeof **cells);
    *cap = nc;
}

static int next_tab(int col)
{
    return (col / 8 + 1) * 8;
}

static void flush_line(struct cell *cells, size_t cap, int tabs_out)
{
    size_t col, maxcol = 0;
    int outcol = 0;
    (void)cap;
    for (col = 0; col < cap; col++)
        if (cells[col].n) maxcol = col + 1;
    for (col = 0; col < maxcol; col++) {
        struct cell *c = &cells[col];
        size_t k;
        if (!c->n) continue;
        if ((int)col > outcol) {
            int n = (int)col - outcol;
            while (n-- > 0) { putchar(' '); outcol++; }
        }
        if (c->seq[0] == '\t' && c->n == 1) {
            putchar('\t');
            outcol = next_tab(outcol);
        } else if (tabs_out && c->seq[0] == ' ' && c->n == 1) {
            int run = 0, used = 0;
            size_t k2 = col;
            while (k2 < maxcol && cells[k2].n == 1 && cells[k2].seq[0] == ' ') {
                run++;
                k2++;
            }
            while (used < run) {
                int stop = next_tab(outcol);
                int need = stop - outcol;
                if (need <= run - used) {
                    putchar('\t');
                    outcol = stop;
                    used += need;
                } else break;
            }
            while (used < run) { putchar(' '); outcol++; used++; }
            col = k2 - 1;
        } else {
            for (k = 0; k < c->n; k++) {
                if (k > 0) putchar('\b');
                putchar(c->seq[k]);
            }
            outcol = (int)col + 1;
        }
    }
    putchar('\n');
    for (col = 0; col < cap; col++) {
        free(cells[col].seq);
        cells[col].seq = NULL;
        cells[col].n = 0;
    }
}

int main(int argc, char **argv)
{
    int opt;
    int no_bs = 0, fine = 0, pass = 0, tabs_out = 0, spaces = 0;
    long lines = 128;
    int status = 0;
    size_t cap = 0;
    struct cell *cells = NULL;
    size_t col = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "bfphxl:")) != -1) {
        switch (opt) {
        case 'b': no_bs = 1; break;
        case 'f': fine = 1; break;
        case 'p': pass = 1; break;
        case 'h': tabs_out = 1; break;
        case 'x': spaces = 1; break;
        case 'l': {
            char *ep;
            errno = 0;
            lines = strtol(optarg, &ep, 10);
            if (errno || *ep || lines <= 0) { cu_error(1, 0, "invalid line count '%s'", optarg); return 1; }
            break;
        }
        default: return 2;
        }
    }
    (void)fine; (void)lines;
    if (tabs_out && spaces) {
        cu_error(1, 0, "options -h and -x are mutually exclusive");
        return 1;
    }
    if (optind < argc) {
        cu_error(1, 0, "col: standard input only");
        return 1;
    }
    {
        int c;
        while ((c = getchar()) != EOF) {
            if (c == '\n' || c == '\f') {
                flush_line(cells, cap, tabs_out);
                col = 0;
                continue;
            }
            if (c == '\b') {
                if (col > 0) col--;
                continue;
            }
            if (c == '\r') {
                col = 0;
                continue;
            }
            if (c == '\t') {
                if (spaces) {
                    int n = next_tab((int)col) - (int)col;
                    while (n-- > 0) {
                        line_grow(&cells, &cap, col + 1);
                        cell_add(&cells[col], ' ', no_bs);
                        col++;
                    }
                } else {
                    line_grow(&cells, &cap, col + 1);
                    cell_add(&cells[col], '\t', no_bs);
                    col = (size_t)next_tab((int)col);
                }
                continue;
            }
            if (c == 27) {
                int n = getchar();
                (void)n;
                continue;
            }
            if (c >= 0x20 || (pass && c >= 0)) {
                line_grow(&cells, &cap, col + 1);
                cell_add(&cells[col], (char)c, no_bs);
                col++;
            }
        }
        if (col > 0 || (cap > 0 && cells[0].n)) {
            /* Flush a final line only if it has visible content. */
            size_t k;
            int any = 0;
            for (k = 0; k < cap; k++) if (cells[k].n) { any = 1; break; }
            if (any) flush_line(cells, cap, tabs_out);
        }
    }
    for (size_t k = 0; k < cap; k++) free(cells[k].seq);
    free(cells);
    if (ferror(stdin)) { cu_error(0, errno, "read error"); status = 1; }
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
