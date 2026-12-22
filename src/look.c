#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int cmp_fold_prefix(const char *line, size_t llen, const char *key,
                           size_t klen, int fold, int dict)
{
    size_t i = 0, j = 0;
    while (i < klen && j < llen) {
        unsigned char a = (unsigned char)key[i];
        unsigned char b = (unsigned char)line[j];
        if (fold) { a = (unsigned char)tolower(a); b = (unsigned char)tolower(b); }
        if (dict) {
            while (i < klen && !isalnum((unsigned char)key[i]) && !isspace((unsigned char)key[i])) i++;
            while (j < llen && !isalnum((unsigned char)line[j]) && !isspace((unsigned char)line[j])) j++;
            if (i >= klen || j >= llen) break;
            a = (unsigned char)key[i];
            b = (unsigned char)line[j];
            if (fold) { a = (unsigned char)tolower(a); b = (unsigned char)tolower(b); }
        }
        if (a != b) return -1;
        i++; j++;
    }
    return i == klen ? 0 : -1;
}

int main(int argc, char **argv)
{
    int opt, fold = 0, dict = 0, status = 1;
    const char *term = NULL;
    const char *files[1024];
    int nfiles = 0;
    const char *key;
    size_t klen;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "adft:")) != -1) {
        switch (opt) {
        case 'a': break;
        case 'd': dict = 1; break;
        case 'f': fold = 1; break;
        case 't': if (optarg) term = optarg; break;
        default: return 2;
        }
    }
    if (optind >= argc) { cu_error(2, 0, "usage: look [-df] [-t term] string [file]"); return 2; }
    key = argv[optind++];
    (void)term;
    klen = strlen(key);
    while (optind < argc && nfiles < 1024) files[nfiles++] = argv[optind++];
    if (nfiles == 0) files[nfiles++] = "/usr/share/dict/words";
    {
        int found = 0, fi;
        for (fi = 0; fi < nfiles; fi++) {
            FILE *fp = fopen(files[fi], "r");
            char *line = NULL;
            size_t cap = 0;
            ssize_t n;
            if (!fp) { cu_error(0, errno, "%s", files[fi]); status = 2; continue; }
            while ((n = getline(&line, &cap, fp)) >= 0) {
                size_t len = (size_t)n;
                if (len > 0 && line[len - 1] == '\n') len--;
                if (len > 0 && line[len - 1] == '\r') len--;
                if (cmp_fold_prefix(line, len, key, klen, fold, dict) == 0) {
                    fwrite(line, 1, (size_t)n, fp == stdin ? stdout : stdout);
                    if (n == 0 || line[n - 1] != '\n') putchar('\n');
                    found = 1;
                }
            }
            if (ferror(fp)) { cu_error(0, errno, "%s", files[fi]); status = 2; }
            free(line);
            if (fp != stdin) fclose(fp);
        }
        if (found && status == 1) status = 0;
    }
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 2; }
    return status;
}
