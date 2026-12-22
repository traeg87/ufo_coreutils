#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

static int zero_terminated;

static void digest_fd(int fd, int algo, unsigned char *out)
{
    struct cu_hash c;
    static unsigned char buf[65536];
    cu_hash_init(&c, algo);
    for (;;) {
        ssize_t n = read(fd, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            return;
        }
        if (n == 0) break;
        cu_hash_update(&c, buf, (size_t)n);
    }
    cu_hash_final(&c, out);
}

static void hex(const unsigned char *d, size_t n, char *out)
{
    static const char h[] = "0123456789abcdef";
    size_t i;
    for (i = 0; i < n; i++) {
        out[i * 2] = h[d[i] >> 4];
        out[i * 2 + 1] = h[d[i] & 15];
    }
    out[n * 2] = '\0';
}

static int hash_file(const char *path, int algo, int tag, char *hexout)
{
    int fd;
    unsigned char d[64];
    if (!path || strcmp(path, "-") == 0) {
        digest_fd(STDIN_FILENO, algo, d);
    } else {
        fd = open(path, O_RDONLY);
        if (fd < 0) {
            cu_error(0, errno, "%s", path);
            return -1;
        }
        digest_fd(fd, algo, d);
        if (close(fd) != 0) {
            cu_error(0, errno, "%s", path);
            return -1;
        }
    }
    hex(d, (size_t)cu_hash_size(algo), hexout);
    if (tag) {
        const char *nm = algo == CU_HASH_MD5 ? "MD5" : algo == CU_HASH_SHA1 ? "SHA1" :
                         algo == CU_HASH_SHA224 ? "SHA224" : algo == CU_HASH_SHA256 ? "SHA256" :
                         algo == CU_HASH_SHA384 ? "SHA384" : "SHA512";
        printf("%s (%s) = %s%c", nm, path && strcmp(path, "-") ? path : "-", hexout,
               zero_terminated ? '\0' : '\n');
    }
    return 0;
}

static int check_file(const char *listpath, int algo, int quiet, int status_only, int warn,
                      int ignore_missing)
{
    FILE *fp;
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int failed = 0, badfmt = 0, status = 0;

    if (!listpath || strcmp(listpath, "-") == 0) fp = stdin;
    else {
        fp = fopen(listpath, "r");
        if (!fp) {
            cu_error(0, errno, "%s", listpath);
            return 1;
        }
    }
    while ((n = getline(&line, &cap, fp)) >= 0) {
        char *p = line, *name;
        char hexbuf[129];
        char got[129];
        int len = cu_hash_size(algo) * 2;
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = '\0';
        if ((int)n < len || strchr("0123456789abcdefABCDEF", p[0]) == NULL) {
            if (warn) fprintf(stderr, "%s: %s: improperly formatted line\n", cu_prog, listpath ? listpath : "-");
            badfmt = 1;
            continue;
        }
        memcpy(hexbuf, p, (size_t)len);
        hexbuf[len] = '\0';
        p += len;
        if (*p != ' ' && *p != '\t') {
            if (warn) fprintf(stderr, "%s: %s: improperly formatted line\n", cu_prog, listpath ? listpath : "-");
            badfmt = 1;
            continue;
        }
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '*' || *p == ' ') p++;
        name = p;
        if (!*name) {
            if (warn) fprintf(stderr, "%s: %s: improperly formatted line\n", cu_prog, listpath ? listpath : "-");
            badfmt = 1;
            continue;
        }
        if (ignore_missing && access(name, R_OK) != 0 && errno == ENOENT) continue;
        if (hash_file(name, algo, 0, got) != 0) {
            if (ignore_missing && errno == ENOENT) continue;
            failed = 1;
            continue;
        }
        if (strncasecmp(hexbuf, got, (size_t)len) != 0) {
            failed = 1;
            if (!status_only) printf("%s: FAILED\n", name);
        } else if (!status_only && !quiet) {
            printf("%s: OK\n", name);
        }
    }
    free(line);
    if (ferror(fp)) {
        cu_error(0, errno, "read error");
        status = 1;
    }
    if (fp != stdin) fclose(fp);
    if (failed || badfmt) status = 1;
    if (!status_only) {
        if (badfmt) fprintf(stderr, "%s: WARNING: %d line(s) are improperly formatted\n", cu_prog, badfmt);
    }
    return status;
}

int cu_hashsum_main(int argc, char **argv, int algo)
{
    int check = 0, tag = 0, quiet = 0, status_only = 0, warn = 0, strict = 0;
    int ignore_missing = 0, i, status = 0;
    int nfiles = 0, endopts = 0;
    char **files;

    cu_init(argv[0]);
    files = cu_xmalloc((size_t)(argc > 1 ? argc : 1) * sizeof *files);
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!endopts && strcmp(a, "--") == 0) { endopts = 1; continue; }
        if (!endopts && a[0] == '-' && a[1] != '\0') {
            if (a[1] == '-') {
                if (strcmp(a, "--tag") == 0) tag = 1;
                else if (strcmp(a, "--quiet") == 0) quiet = 1;
                else if (strcmp(a, "--status") == 0) status_only = 1;
                else if (strcmp(a, "--warn") == 0) warn = 1;
                else if (strcmp(a, "--strict") == 0) strict = 1;
                else if (strcmp(a, "--ignore-missing") == 0) ignore_missing = 1;
                else if (strcmp(a, "--zero") == 0) zero_terminated = 1;
                else if (strcmp(a, "--check") == 0) check = 1;
                else if (strcmp(a, "--binary") == 0 || strcmp(a, "--text") == 0) { }
                else { cu_error(2, 0, "unrecognized option '%s'", a); free(files); return 2; }
            } else {
                const char *p = a + 1;
                for (; *p; p++) {
                    if (*p == 'b' || *p == 't') continue;
                    if (*p == 'c') { check = 1; continue; }
                    if (*p == 'w') { warn = 1; continue; }
                    if (*p == 'z') { zero_terminated = 1; continue; }
                    cu_error(2, 0, "invalid option -- '%c'", *p);
                    free(files);
                    return 2;
                }
            }
            continue;
        }
        files[nfiles++] = argv[i];
    }
    if (check) {
        if (nfiles == 0) status = check_file(NULL, algo, quiet, status_only, warn, ignore_missing);
        else {
            for (i = 0; i < nfiles; i++)
                if (check_file(files[i], algo, quiet, status_only, warn, ignore_missing) != 0) status = 1;
        }
        (void)strict;
        free(files);
        return status;
    }
    if (nfiles == 0) {
        char hx[129];
        if (hash_file(NULL, algo, tag, hx) != 0) status = 1;
        else if (!tag && printf("%s  -%c", hx, zero_terminated ? '\0' : '\n') < 0) status = 1;
    } else {
        for (i = 0; i < nfiles; i++) {
            char hx[129];
            if (hash_file(files[i], algo, tag, hx) != 0) { status = 1; continue; }
            if (!tag && printf("%s  %s%c", hx, strcmp(files[i], "-") == 0 ? "-" : files[i],
                                zero_terminated ? '\0' : '\n') < 0)
                status = 1;
        }
    }
    free(files);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
