#include "cu.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int valid_mode(const char *s)
{
    const char *p = s;
    if (!*p) return 0;
    if (strcmp(p, "L") == 0 || strcmp(p, "0") == 0) return 1;
    for (; *p; p++) if (*p < '0' || *p > '9') return 0;
    return 1;
}

static char *lib_path(const char *argv0)
{
    const char *slash = strrchr(argv0 ? argv0 : "", '/');
    size_t dl = slash ? (size_t)(slash - argv0) : 1;
    const char *name = "/libstdbuf.so";
    char *p;
    if (!slash) {
        p = cu_xmalloc(2 + strlen(name) + 1);
        memcpy(p, ".", 1);
        memcpy(p + 1, name, strlen(name) + 1);
    } else {
        p = cu_xmalloc(dl + strlen(name) + 1);
        memcpy(p, argv0, dl);
        memcpy(p + dl, name, strlen(name) + 1);
    }
    return p;
}

int main(int argc, char **argv)
{
    const char *in = NULL, *out = NULL, *err = NULL;
    int i = 1, endopts = 0;
    char *lib;

    cu_init(argv[0]);
    for (; i < argc; i++) {
        const char *a = argv[i];
        if (!endopts && strcmp(a, "--") == 0) { endopts = 1; continue; }
        if (!endopts && (strcmp(a, "-i") == 0 || strcmp(a, "--input") == 0)) {
            if (i + 1 >= argc) { cu_error(125, 0, "option '%s' requires an argument", a); return 125; }
            in = argv[++i];
            continue;
        }
        if (!endopts && (strcmp(a, "-o") == 0 || strcmp(a, "--output") == 0)) {
            if (i + 1 >= argc) { cu_error(125, 0, "option '%s' requires an argument", a); return 125; }
            out = argv[++i];
            continue;
        }
        if (!endopts && (strcmp(a, "-e") == 0 || strcmp(a, "--error") == 0)) {
            if (i + 1 >= argc) { cu_error(125, 0, "option '%s' requires an argument", a); return 125; }
            err = argv[++i];
            continue;
        }
        if (!endopts && strncmp(a, "--input=", 8) == 0) { in = a + 8; continue; }
        if (!endopts && strncmp(a, "--output=", 9) == 0) { out = a + 9; continue; }
        if (!endopts && strncmp(a, "--error=", 8) == 0) { err = a + 8; continue; }
        if (!endopts && a[0] == '-' && a[1] == 'i' && a[2]) { in = a + 2; continue; }
        if (!endopts && a[0] == '-' && a[1] == 'o' && a[2]) { out = a + 2; continue; }
        if (!endopts && a[0] == '-' && a[1] == 'e' && a[2]) { err = a + 2; continue; }
        if (!endopts && a[0] == '-' && a[1] != '\0') {
            cu_error(125, 0, "unrecognized option '%s'", a);
            return 125;
        }
        break;
    }
    if (i >= argc) { cu_error(125, 0, "missing operand"); return 125; }
    if (in && !valid_mode(in)) { cu_error(125, 0, "invalid mode '%s'", in); return 125; }
    if (out && !valid_mode(out)) { cu_error(125, 0, "invalid mode '%s'", out); return 125; }
    if (err && !valid_mode(err)) { cu_error(125, 0, "invalid mode '%s'", err); return 125; }
    lib = lib_path(argv[0]);
    if (access(lib, R_OK) != 0) {
        char *alt = cu_xmalloc(strlen(lib) + 4);
        char *slash = strrchr(lib, '/');
        if (slash) {
            size_t dl = (size_t)(slash - lib);
            memcpy(alt, lib, dl);
            memcpy(alt + dl, "/../libstdbuf.so", 17);
            free(lib);
            lib = alt;
        } else {
            free(alt);
        }
        if (access(lib, R_OK) != 0) {
            cu_error(0, errno, "cannot find preload library '%s'", lib);
            free(lib);
            return 125;
        }
    }
#if defined(__APPLE__)
    setenv("DYLD_INSERT_LIBRARIES", lib, 1);
#else
    setenv("LD_PRELOAD", lib, 1);
#endif
#if defined(CU_ASAN_PRELOAD)
    {
        const char *ao = getenv("ASAN_OPTIONS");
        if (!ao || !*ao) {
            setenv("ASAN_OPTIONS", "verify_asan_link_order=0", 1);
        } else if (!strstr(ao, "verify_asan_link_order=")) {
            size_t n = strlen(ao) + 32;
            char *nv = cu_xmalloc(n);
            snprintf(nv, n, "%s:verify_asan_link_order=0", ao);
            setenv("ASAN_OPTIONS", nv, 1);
            free(nv);
        }
    }
#endif
    free(lib);
    if (in) setenv("_STDBUF_I", in, 1);
    if (out) setenv("_STDBUF_O", out, 1);
    if (err) setenv("_STDBUF_E", err, 1);
    execvp(argv[i], &argv[i]);
    {
        int e = errno;
        cu_error(0, e, "failed to run command '%s'", argv[i]);
        return e == ENOENT ? 127 : 126;
    }
}
