#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct node {
    char *name;
    int indeg;
    int *adj;
    size_t nadj, cap;
};

static struct node *nodes;
static size_t nnodes, cap_nodes;

/* Min-heap of zero-indegree node indexes, smallest index first. */
static size_t *heap;
static size_t hlen, hcap;

static void heap_push(size_t v)
{
    size_t i;
    if (hlen == hcap) {
        hcap = hcap ? hcap * 2 : 64;
        heap = cu_xrealloc(heap, hcap * sizeof *heap);
    }
    i = hlen++;
    while (i > 0) {
        size_t p = (i - 1) / 2;
        if (heap[p] <= v) break;
        heap[i] = heap[p];
        i = p;
    }
    heap[i] = v;
}

static size_t heap_pop(void)
{
    size_t top = heap[0];
    size_t last = heap[--hlen];
    size_t i = 0;
    for (;;) {
        size_t c = 2 * i + 1;
        if (c >= hlen) break;
        if (c + 1 < hlen && heap[c + 1] < heap[c]) c++;
        if (last <= heap[c]) break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = last;
    return top;
}

static size_t intern(const char *s)
{
    size_t i;
    for (i = 0; i < nnodes; i++)
        if (strcmp(nodes[i].name, s) == 0) return i;
    if (nnodes == cap_nodes) {
        cap_nodes = cap_nodes ? cap_nodes * 2 : 64;
        nodes = cu_xrealloc(nodes, cap_nodes * sizeof *nodes);
    }
    memset(&nodes[nnodes], 0, sizeof nodes[nnodes]);
    nodes[nnodes].name = cu_xstrdup(s);
    return nnodes++;
}

static void add_edge(size_t a, size_t b)
{
    struct node *n = &nodes[a];
    if (n->nadj == n->cap) {
        n->cap = n->cap ? n->cap * 2 : 4;
        n->adj = cu_xrealloc(n->adj, n->cap * sizeof *n->adj);
    }
    n->adj[n->nadj++] = (int)b;
    nodes[b].indeg++;
}

static char *next_token(char **pp)
{
    char *p = *pp;
    char *start;
    while (*p && isspace((unsigned char)*p)) p++;
    if (!*p) { *pp = p; return NULL; }
    start = p;
    while (*p && !isspace((unsigned char)*p)) p++;
    if (*p) *p++ = '\0';
    *pp = p;
    return start;
}

int main(int argc, char **argv)
{
    FILE *fp = stdin;
    char *line = NULL;
    size_t cap = 0;
    char **tokens = NULL;
    size_t ntok = 0, cap_tok = 0;
    int i = 1, status = 0;
    size_t k, emitted = 0;

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) i = 2;
    if (argc - i > 1) {
        cu_error(2, 0, "usage: tsort [file]");
        return 2;
    }
    if (argc - i == 1) {
        fp = fopen(argv[i], "r");
        if (!fp) {
            cu_error(1, errno, "%s", argv[i]);
            return 1;
        }
    }
    for (;;) {
        ssize_t len = getline(&line, &cap, fp);
        char *p, *tok;
        if (len < 0) break;
        p = line;
        while ((tok = next_token(&p)) != NULL) {
            if (ntok == cap_tok) {
                cap_tok = cap_tok ? cap_tok * 2 : 64;
                tokens = cu_xrealloc(tokens, cap_tok * sizeof *tokens);
            }
            tokens[ntok++] = cu_xstrdup(tok);
        }
    }
    if (ferror(fp)) {
        cu_error(1, errno, "read error");
        status = 1;
    }
    if (fp != stdin) fclose(fp);
    free(line);
    if (ntok % 2 != 0) {
        cu_error(0, 0, "odd number of tokens");
        status = 1;
    } else {
        for (k = 0; k < ntok; k += 2)
            add_edge(intern(tokens[k]), intern(tokens[k + 1]));
        for (k = 0; k < nnodes; k++)
            if (nodes[k].indeg == 0) heap_push(k);
        while (emitted < nnodes) {
            size_t pick, e;
            if (hlen == 0) {
                cu_error(0, 0, "cycle in data");
                status = 1;
                break;
            }
            pick = heap_pop();
            emitted++;
            puts(nodes[pick].name);
            for (e = 0; e < nodes[pick].nadj; e++) {
                size_t dep = (size_t)nodes[pick].adj[e];
                if (--nodes[dep].indeg == 0) heap_push(dep);
            }
        }
    }
    for (k = 0; k < ntok; k++) free(tokens[k]);
    free(tokens);
    free(heap);
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
