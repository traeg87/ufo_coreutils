#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char **targs;
static int tnargs, tpos, tsyntax;

static int is_unary_op(const char *s)
{
    static const char *ops[] = {
        "-n", "-z", "-b", "-c", "-d", "-e", "-f", "-g", "-h", "-L", "-p",
        "-r", "-w", "-x", "-s", "-S", "-t", "-u", "-k", "-O", "-G", NULL
    };
    int i;
    for (i = 0; ops[i]; i++)
        if (strcmp(s, ops[i]) == 0) return 1;
    return 0;
}

static int is_binary_op(const char *s)
{
    static const char *ops[] = {
        "=", "!=", "-eq", "-ne", "-lt", "-le", "-gt", "-ge", NULL
    };
    int i;
    for (i = 0; ops[i]; i++)
        if (strcmp(s, ops[i]) == 0) return 1;
    return 0;
}

static int parse_integer(const char *s, long long *out)
{
    char *end;
    long long v;
    if (!s || !*s) return -1;
    errno = 0;
    v = strtoll(s, &end, 10);
    if (errno || end == s || *end != '\0') return -1;
    *out = v;
    return 0;
}

/* Returns 0/1, or -1 on integer syntax error. */
static int eval_unary(const char *op, const char *arg)
{
    struct stat st;
    int r;

    if (strcmp(op, "-n") == 0) return arg[0] != '\0';
    if (strcmp(op, "-z") == 0) return arg[0] == '\0';
    if (strcmp(op, "-t") == 0) {
        long long fd;
        if (parse_integer(arg, &fd) != 0) return -1;
        if (fd < 0 || fd > INT_MAX) return 0;
        return isatty((int)fd) ? 1 : 0;
    }
    if (strcmp(op, "-h") == 0 || strcmp(op, "-L") == 0) {
        if (lstat(arg, &st) != 0) return 0;
        return S_ISLNK(st.st_mode) ? 1 : 0;
    }
    if (strcmp(op, "-r") == 0) return access(arg, R_OK) == 0;
    if (strcmp(op, "-w") == 0) return access(arg, W_OK) == 0;
    if (strcmp(op, "-x") == 0) return access(arg, X_OK) == 0;
    if (stat(arg, &st) != 0) return 0;
    if (strcmp(op, "-b") == 0) return S_ISBLK(st.st_mode) ? 1 : 0;
    if (strcmp(op, "-c") == 0) return S_ISCHR(st.st_mode) ? 1 : 0;
    if (strcmp(op, "-d") == 0) return S_ISDIR(st.st_mode) ? 1 : 0;
    if (strcmp(op, "-e") == 0) return 1;
    if (strcmp(op, "-f") == 0) return S_ISREG(st.st_mode) ? 1 : 0;
    if (strcmp(op, "-g") == 0) return (st.st_mode & S_ISGID) ? 1 : 0;
    if (strcmp(op, "-p") == 0) return S_ISFIFO(st.st_mode) ? 1 : 0;
    if (strcmp(op, "-s") == 0) return st.st_size > 0 ? 1 : 0;
    if (strcmp(op, "-S") == 0) return S_ISSOCK(st.st_mode) ? 1 : 0;
    if (strcmp(op, "-u") == 0) return (st.st_mode & S_ISUID) ? 1 : 0;
    if (strcmp(op, "-k") == 0) return (st.st_mode & 01000) ? 1 : 0;
    if (strcmp(op, "-O") == 0) return st.st_uid == geteuid() ? 1 : 0;
    if (strcmp(op, "-G") == 0) return st.st_gid == getegid() ? 1 : 0;
    r = 0;
    return r;
}

static int eval_binary(const char *l, const char *op, const char *r)
{
    long long a, b;
    int numeric = 0;

    if (strcmp(op, "=") == 0) return strcmp(l, r) == 0;
    if (strcmp(op, "!=") == 0) return strcmp(l, r) != 0;
    if (parse_integer(l, &a) != 0 || parse_integer(r, &b) != 0) return -1;
    numeric = 1;
    if (!numeric) return 0;
    if (strcmp(op, "-eq") == 0) return a == b;
    if (strcmp(op, "-ne") == 0) return a != b;
    if (strcmp(op, "-lt") == 0) return a < b;
    if (strcmp(op, "-le") == 0) return a <= b;
    if (strcmp(op, "-gt") == 0) return a > b;
    if (strcmp(op, "-ge") == 0) return a >= b;
    return 0;
}

static int parse_or(void);

static int parse_primary(void)
{
    const char *tok;
    if (tpos >= tnargs) { tsyntax = 1; return 0; }
    tok = targs[tpos];
    if (strcmp(tok, "(") == 0) {
        int r;
        tpos++;
        r = parse_or();
        if (tpos >= tnargs || strcmp(targs[tpos], ")") != 0) {
            tsyntax = 1;
            return 0;
        }
        tpos++;
        return r;
    }
    if (is_unary_op(tok) && tpos + 1 < tnargs) {
        int r;
        tpos++;
        r = eval_unary(tok, targs[tpos]);
        if (r < 0) tsyntax = 1;
        tpos++;
        return r;
    }
    if (is_binary_op(tok)) { tsyntax = 1; return 0; }
    tpos++;
    if (tpos < tnargs && is_binary_op(targs[tpos])) {
        const char *op = targs[tpos++];
        int r;
        if (tpos >= tnargs) { tsyntax = 1; return 0; }
        r = eval_binary(tok, op, targs[tpos]);
        if (r < 0) tsyntax = 1;
        tpos++;
        return r;
    }
    return tok[0] != '\0';
}

static int parse_not(void)
{
    if (tpos < tnargs && strcmp(targs[tpos], "!") == 0 && tpos + 1 < tnargs) {
        tpos++;
        return !parse_not();
    }
    return parse_primary();
}

static int parse_and(void)
{
    int r = parse_not();
    while (tpos < tnargs && strcmp(targs[tpos], "-a") == 0) {
        int b;
        tpos++;
        b = parse_not();
        r = (r && b) ? 1 : 0;
    }
    return r;
}

static int parse_or(void)
{
    int r = parse_and();
    while (tpos < tnargs && strcmp(targs[tpos], "-o") == 0) {
        int b;
        tpos++;
        b = parse_and();
        r = (r || b) ? 1 : 0;
    }
    return r;
}

static int general_parse(char **a, int n)
{
    targs = a;
    tnargs = n;
    tpos = 0;
    tsyntax = 0;
    {
        int r = parse_or();
        if (tpos != tnargs) tsyntax = 1;
        if (tsyntax) return -1;
        return r;
    }
}

static int test_n(char **a, int n)
{
    if (n == 0) return 0;
    if (n == 1) return a[0][0] != '\0';
    if (n == 2) {
        if (strcmp(a[0], "!") == 0) return a[1][0] == '\0';
        if (is_unary_op(a[0])) {
            int r = eval_unary(a[0], a[1]);
            return r < 0 ? -1 : r;
        }
        return -1;
    }
    if (n == 3) {
        if (is_binary_op(a[1])) {
            int r = eval_binary(a[0], a[1], a[2]);
            return r < 0 ? -1 : r;
        }
        if (strcmp(a[0], "!") == 0) {
            int r = test_n(a + 1, 2);
            return r < 0 ? -1 : !r;
        }
        if (strcmp(a[0], "(") == 0 && strcmp(a[2], ")") == 0)
            return a[1][0] != '\0';
    }
    if (n == 4) {
        if (strcmp(a[0], "!") == 0) {
            int r = test_n(a + 1, 3);
            return r < 0 ? -1 : !r;
        }
        if (strcmp(a[0], "(") == 0 && strcmp(a[3], ")") == 0) {
            int r = test_n(a + 1, 2);
            return r < 0 ? -1 : r;
        }
    }
    return general_parse(a, n);
}

int main(int argc, char **argv)
{
    int is_bracket, n, r;
    char **args;

    cu_init(argv[0]);
    is_bracket = (strcmp(cu_prog, "[") == 0);
    args = argv + 1;
    n = argc - 1;
    if (is_bracket) {
        if (n < 1 || strcmp(args[n - 1], "]") != 0) {
            cu_error(0, 0, "missing ']'");
            return 2;
        }
        n--;
    }
    r = test_n(args, n);
    if (r < 0) {
        cu_error(0, 0, "syntax error or invalid integer");
        return 2;
    }
    return r ? 0 : 1;
}
