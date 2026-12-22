#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;
static char *empty_env[] = { NULL };

static void add_word(char ***arr, size_t *n, size_t *cap, char *word)
{
    if (*n + 1 >= *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = cu_xrealloc(*arr, *cap * sizeof **arr);
    }
    (*arr)[(*n)++] = word;
    (*arr)[*n] = NULL;
}

static void split_string(const char *s, char ***arr, size_t *n, size_t *cap)
{
    const char *p = s;
    while (*p) {
        char *word;
        size_t wlen = 0, wcap = 32;
        int quote = 0;
        while (isspace((unsigned char)*p)) p++;
        if (!*p) break;
        word = cu_xmalloc(wcap);
        while (*p) {
            unsigned char c = (unsigned char)*p;
            if (quote) {
                if (c == (unsigned char)quote) { quote = 0; p++; continue; }
            } else {
                if (c == '\'' || c == '"') { quote = c; p++; continue; }
                if (c == '\\' && p[1]) { p++; c = (unsigned char)*p; }
                else if (isspace(c)) break;
            }
            if (wlen + 2 > wcap) { wcap *= 2; word = cu_xrealloc(word, wcap); }
            word[wlen++] = (char)c;
            p++;
        }
        word[wlen] = '\0';
        add_word(arr, n, cap, word);
    }
}

int main(int argc, char **argv)
{
    int opt, clear = 0, null_out = 0, status = 0, debug = 0;
    char **unset = cu_xcalloc(16, sizeof *unset);
    size_t nunset = 0, capunset = 16;
    char **extra = cu_xcalloc(16, sizeof *extra);
    size_t nextra = 0, capextra = 16;
    const char *chdir_dir = NULL;
    const char *argv0_name = NULL;
    int i;
    char **args;
    size_t nargs = 0, capargs;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "+i0u:C:S:a:D")) != -1) {
        switch (opt) {
        case 'i': clear = 1; break;
        case 'D': debug = 1; break;
        case '0': null_out = 1; break;
        case 'a': argv0_name = optarg; break;
        case 'u':
            if (nunset + 1 >= capunset) { capunset *= 2; unset = cu_xrealloc(unset, capunset * sizeof *unset); }
            unset[nunset++] = cu_xstrdup(optarg);
            break;
        case 'C': chdir_dir = optarg; break;
        case 'S': split_string(optarg, &extra, &nextra, &capextra); break;
        default: free(unset); free(extra); return 125;
        }
    }
    if (optind < argc && strcmp(argv[optind], "-") == 0) {
        clear = 1;
        optind++;
    }
    if (clear) environ = empty_env;
    for (i = 0; i < (int)nunset; i++) {
        unsetenv(unset[i]);
        free(unset[i]);
    }
    free(unset);
    if (chdir_dir && chdir(chdir_dir) != 0) {
        cu_error(0, errno, "%s", chdir_dir);
        for (i = 0; i < (int)nextra; i++) free(extra[i]);
        free(extra);
        return 125;
    }
    capargs = nextra + (size_t)(argc - optind) + 2;
    args = cu_xcalloc(capargs, sizeof *args);
    args[nargs++] = argv[0];
    for (i = 0; i < (int)nextra; i++) args[nargs++] = extra[i];
    for (i = optind; i < argc; i++) args[nargs++] = argv[i];
    args[nargs] = NULL;
    i = 1;
    while (i < (int)nargs) {
        char *eq = strchr(args[i], '=');
        if (!eq) break;
        if (eq == args[i]) {
            cu_error(0, 0, "invalid environment variable name: '%s'", args[i]);
            status = 125;
            goto out;
        }
        {
            char *name = cu_xstrndup(args[i], (size_t)(eq - args[i]));
            if (debug) fprintf(stderr, "setenv:   %s\n", args[i]);
            if (setenv(name, eq + 1, 1) != 0) {
                int e = errno;
                cu_error(0, 0, "cannot set '%s': %s", name, strerror(e));
                free(name);
                status = 125;
                goto out;
            }
            free(name);
        }
        i++;
    }
    if (i == (int)nargs) {
        char **p;
        for (p = environ; p && *p; p++) {
            fputs(*p, stdout);
            putchar(null_out ? '\0' : '\n');
        }
        if (fflush(stdout) != 0 || ferror(stdout)) {
            cu_error(0, errno, "write error");
            status = 125;
        }
        goto out;
    }
    if (debug) {
        size_t j;
        fprintf(stderr, "executing: %s\n", args[i]);
        for (j = (size_t)i; j < nargs; j++)
            fprintf(stderr, "   arg[%d]= ‘%s’\n", (int)(j - (size_t)i), args[j]);
    }
    if (argv0_name) {
        size_t rest = nargs - (size_t)i;
        char **eargv = cu_xcalloc(rest + 1, sizeof *eargv);
        size_t j;
        eargv[0] = (char *)argv0_name;
        for (j = 0; j < rest; j++) eargv[j + 1] = args[i + 1 + (int)j];
        execvp(args[i], eargv);
    } else {
        execvp(args[i], &args[i]);
    }
    {
        int e = errno;
        cu_error(0, e, "%s", args[i]);
        status = e == ENOENT ? 127 : 126;
    }
out:
    for (i = 0; i < (int)nextra; i++) free(extra[i]);
    free(extra);
    free(args);
    return status;
}
