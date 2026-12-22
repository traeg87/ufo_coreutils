#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static unsigned long rstate;
static unsigned rnd(void)
{
    rstate ^= rstate << 13;
    rstate ^= rstate >> 7;
    rstate ^= rstate << 17;
    return (unsigned)(rstate >> 16);
}

static char *join(const char *dir, const char *name)
{
    size_t dl = strlen(dir), nl = strlen(name);
    int slash = !(dl > 0 && dir[dl - 1] == '/');
    char *p = cu_xmalloc(dl + nl + 2);
    memcpy(p, dir, dl);
    if (slash) p[dl++] = '/';
    memcpy(p + dl, name, nl + 1);
    return p;
}

int main(int argc, char **argv)
{
    int i = 1, dflag = 0, qflag = 0, uflag = 0, tflag = 0, use_tmpdir = 0;
    const char *pdir = NULL, *suffix = NULL, *tmpl = NULL;
    char *full, *suf_tmpl;
    size_t xstart, xlen, tlen, slen, j;
    int attempt;
    static const char alpha[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

    cu_init(argv[0]);
    rstate = (unsigned long)time(NULL) ^ ((unsigned long)getpid() << 16) ^ 0x9e3779b9UL;
    if (rstate == 0) rstate = 1;

    for (; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "--") == 0) {
            i++;
            if (i < argc) { tmpl = argv[i++]; }
            if (i < argc) { cu_error(2, 0, "too many arguments"); return 2; }
            break;
        }
        if (strcmp(a, "-d") == 0) { dflag = 1; continue; }
        if (strcmp(a, "-q") == 0) { qflag = 1; continue; }
        if (strcmp(a, "-u") == 0) { uflag = 1; continue; }
        if (strcmp(a, "-t") == 0) { tflag = 1; continue; }
        if (strcmp(a, "-p") == 0) {
            if (i + 1 >= argc) { cu_error(2, 0, "-p requires an argument"); return 2; }
            pdir = argv[++i];
            continue;
        }
        if (strncmp(a, "-p", 2) == 0 && a[2]) { pdir = a + 2; continue; }
        if (strcmp(a, "--tmpdir") == 0) { use_tmpdir = 1; continue; }
        if (strncmp(a, "--tmpdir=", 9) == 0) { pdir = a + 9; use_tmpdir = 1; continue; }
        if (strncmp(a, "--suffix=", 9) == 0) { suffix = a + 9; continue; }
        if (strcmp(a, "--suffix") == 0) {
            if (i + 1 >= argc) { cu_error(2, 0, "--suffix requires an argument"); return 2; }
            suffix = argv[++i];
            continue;
        }
        if (a[0] == '-' && a[1] != '\0') {
            cu_error(2, 0, "unrecognized option '%s'", a);
            return 2;
        }
        if (tmpl) { cu_error(2, 0, "too many arguments"); return 2; }
        tmpl = a;
    }
    if (!tmpl) { tmpl = "tmp.XXXXXXXXXX"; use_tmpdir = 1; }
    if (tflag || use_tmpdir || pdir) {
        if (!pdir) {
            pdir = getenv("TMPDIR");
            if (!pdir || !*pdir) pdir = "/tmp";
        }
        if (tflag || use_tmpdir) {
            const char *base = strrchr(tmpl, '/');
            base = base ? base + 1 : tmpl;
            full = join(pdir, base);
        } else {
            full = join(pdir, tmpl);
        }
    } else {
        full = cu_xstrdup(tmpl);
    }
    tlen = strlen(full);
    slen = suffix ? strlen(suffix) : 0;
    suf_tmpl = cu_xmalloc(tlen + slen + 1);
    memcpy(suf_tmpl, full, tlen + 1);
    if (suffix) memcpy(suf_tmpl + tlen, suffix, slen + 1);
    free(full);

    xstart = tlen;
    while (xstart > 0 && suf_tmpl[xstart - 1] == 'X') xstart--;
    xlen = tlen - xstart;
    if (xlen < 3) {
        free(suf_tmpl);
        cu_error(1, 0, "too few X's in template");
        return 1;
    }
    for (attempt = 0; attempt < 1000; attempt++) {
        char *name = cu_xstrdup(suf_tmpl);
        for (j = xstart; j < tlen; j++) name[j] = alpha[rnd() % (sizeof alpha - 1)];
        if (uflag) {
            struct stat st;
            if (lstat(name, &st) == 0) { free(name); continue; }
            puts(name);
            free(name);
            free(suf_tmpl);
            if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); return 1; }
            return 0;
        }
        if (dflag) {
            if (mkdir(name, 0700) == 0) {
                puts(name);
                free(name);
                free(suf_tmpl);
                if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); return 1; }
                return 0;
            }
        } else {
            int fd = open(name, O_CREAT | O_EXCL | O_RDWR, 0600);
            if (fd >= 0) {
                if (close(fd) != 0) {
                    cu_error(0, errno, "%s", name);
                    unlink(name);
                    free(name);
                    free(suf_tmpl);
                    return 1;
                }
                puts(name);
                free(name);
                free(suf_tmpl);
                if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); return 1; }
                return 0;
            }
        }
        if (errno != EEXIST) {
            if (!qflag) cu_error(0, errno, "%s", name);
            free(name);
            free(suf_tmpl);
            return 1;
        }
        free(name);
    }
    if (!qflag) cu_error(0, 0, "cannot create temp file");
    free(suf_tmpl);
    return 1;
}
