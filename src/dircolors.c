#include "cu.h"

#include <errno.h>
#include <fnmatch.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "dircolors_db.h"

struct entry {
    char key[128];
    char val[256];
};

struct entries {
    struct entry *v;
    size_t n, cap;
};

static void add_entry(struct entries *es, const char *key, const char *val)
{
    size_t i;
    for (i = 0; i < es->n; i++) {
        if (strcmp(es->v[i].key, key) == 0) {
            snprintf(es->v[i].val, sizeof es->v[i].val, "%s", val);
            return;
        }
    }
    if (es->n == es->cap) {
        es->cap = es->cap ? es->cap * 2 : 32;
        es->v = cu_xrealloc(es->v, es->cap * sizeof *es->v);
    }
    snprintf(es->v[es->n].key, sizeof es->v[es->n].key, "%s", key);
    snprintf(es->v[es->n].val, sizeof es->v[es->n].val, "%s", val);
    es->n++;
}

static const struct { const char *kw, *key; } keywords[] = {
    { "RESET", "rs" }, { "NORMAL", "no" }, { "FILE", "fi" },
    { "DIR", "di" }, { "LINK", "ln" }, { "MULTIHARDLINK", "mh" },
    { "FIFO", "pi" }, { "SOCK", "so" }, { "DOOR", "do" },
    { "BLK", "bd" }, { "CHR", "cd" }, { "ORPHAN", "or" },
    { "MISSING", "mi" }, { "SETUID", "su" }, { "SETGID", "sg" },
    { "CAPABILITY", "ca" }, { "STICKY_OTHER_WRITABLE", "tw" },
    { "OTHER_WRITABLE", "ow" }, { "STICKY", "st" }, { "EXEC", "ex" },
    { "LEFTCODE", "lc" }, { "RIGHTCODE", "rc" }, { "ENDCODE", "ec" }
};

static char *trim(char *s)
{
    char *e;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' ||
                     e[-1] == '\n')) e--;
    *e = '\0';
    return s;
}

static char *default_db_text(void)
{
    size_t n = 0, i;
    char *s;
    for (i = 0; dircolors_default_lines[i]; i++)
        n += strlen(dircolors_default_lines[i]) + 1;
    s = cu_xmalloc(n + 1);
    s[0] = '\0';
    for (i = 0; dircolors_default_lines[i]; i++) {
        strcat(s, dircolors_default_lines[i]);
        strcat(s, "\n");
    }
    return s;
}

static void parse_database(const char *text, struct entries *es)
{
    char *copy = cu_xstrdup(text);
    char *line = copy;
    int filter_set = 0, filter_ok = 0;
    while (line) {
        char *next = strchr(line, '\n');
        char *hash, *p, *val;
        size_t i;
        if (next) *next++ = '\0';
        hash = line;
        while ((hash = strchr(hash, '#')) != NULL &&
               hash != line && hash[-1] != ' ' && hash[-1] != '\t')
            hash++;
        if (hash) *hash = '\0';
        p = trim(line);
        if (!*p) { line = next; continue; }
        val = p;
        while (*val && *val != ' ' && *val != '\t') val++;
        if (*val) *val++ = '\0';
        val = trim(val);
        if (strcmp(p, "TERM") == 0 || strcmp(p, "COLORTERM") == 0) {
            const char *env = getenv(strcmp(p, "TERM") == 0 ? "TERM" : "COLORTERM");
            filter_set = 1;
            if (env && fnmatch(val, env, 0) == 0) filter_ok = 1;
            line = next;
            continue;
        }
        if (filter_set && !filter_ok) { line = next; continue; }
        if (strcmp(p, "COLOR") == 0 || strcmp(p, "OPTIONS") == 0 ||
            strcmp(p, "EIGHTBIT") == 0) {
            line = next;
            continue;
        }
        {
            int matched = 0;
            for (i = 0; i < sizeof keywords / sizeof keywords[0]; i++) {
                if (strcmp(p, keywords[i].kw) == 0) {
                    add_entry(es, keywords[i].key, val);
                    matched = 1;
                    break;
                }
            }
            if (!matched) {
                if (p[0] == '.' || p[0] == '*') {
                    char key[128];
                    if (p[0] == '.')
                        snprintf(key, sizeof key, "*%s", p);
                    else
                        snprintf(key, sizeof key, "%s", p);
                    add_entry(es, key, val);
                }
            }
        }
        line = next;
    }
    free(copy);
}

static void shell_quote(FILE *fp, const char *s)
{
    fputc('\'', fp);
    for (; *s; s++) {
        if (*s == '\'') fputs("'\\''", fp);
        else fputc(*s, fp);
    }
    fputc('\'', fp);
}

int main(int argc, char **argv)
{
    int opt, mode = 0; /* 0 sh, 1 csh */
    int shell_set = 0, print_db = 0, print_ls = 0;
    struct entries es;
    char *ls = NULL;
    size_t llen = 0, lcap = 0, i;
    const char *file = NULL;

    memset(&es, 0, sizeof es);
    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "bcpL")) != -1) {
        switch (opt) {
        case 'b': mode = 0; shell_set = 1; break;
        case 'c': mode = 1; shell_set = 1; break;
        case 'p': print_db = 1; break;
        case 'L': print_ls = 1; break;
        default: return 1;
        }
    }
    if (argc - optind > 1) {
        cu_error(0, 0, "extra operand '%s'", argv[optind + 1]);
        return 1;
    }
    if (optind < argc) file = argv[optind];
    if (print_db) {
        size_t j;
        for (j = 0; dircolors_default_lines[j]; j++)
            printf("%s\n", dircolors_default_lines[j]);
        if (fflush(stdout) != 0) return 1;
        return 0;
    }
    if (!shell_set) {
        const char *sh = getenv("SHELL");
        if (sh) {
            size_t n = strlen(sh);
            if ((n >= 3 && strcmp(sh + n - 3, "csh") == 0) ||
                (n >= 4 && strcmp(sh + n - 4, "tcsh") == 0))
                mode = 1;
        }
    }
    if (file) {
        FILE *fp = fopen(file, "r");
        char *buf;
        size_t len;
        if (!fp) {
            cu_error(1, errno, "%s", file);
            return 1;
        }
        buf = cu_slurp_fd(fileno(fp), &len);
        fclose(fp);
        if (!buf) { cu_error(1, errno, "%s", file); return 1; }
        parse_database(buf, &es);
        free(buf);
    } else {
        char *db = default_db_text();
        parse_database(db, &es);
        free(db);
    }
    for (i = 0; i < es.n; i++) {
        size_t need = strlen(es.v[i].key) + strlen(es.v[i].val) + 2;
        if (llen + need + 1 > lcap) {
            lcap = lcap ? lcap * 2 : 1024;
            while (lcap < llen + need + 1) lcap *= 2;
            ls = cu_xrealloc(ls, lcap);
        }
        llen += (size_t)snprintf(ls + llen, lcap - llen, "%s=%s:",
                                 es.v[i].key, es.v[i].val);
    }
    if (!ls) ls = cu_xstrdup("");
    if (print_ls) {
        for (i = 0; i < es.n; i++)
            printf("%s=%s\n", es.v[i].key, es.v[i].val);
    } else if (mode == 0) {
        fputs("LS_COLORS=", stdout);
        shell_quote(stdout, ls);
        fputs(";\nexport LS_COLORS\n", stdout);
    } else {
        fputs("setenv LS_COLORS ", stdout);
        shell_quote(stdout, ls);
        fputc('\n', stdout);
    }
    free(ls);
    free(es.v);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        return 1;
    }
    return 0;
}
