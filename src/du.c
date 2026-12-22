#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <fnmatch.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int aflag, sflag, kflag, xflag, follow_mode, status;
static int apparent_flag, count_links, null_flag, separate_dirs, total_flag, block_opt;
static int human_flag, have_max_depth, have_threshold, threshold_neg, have_time;
static int time_field_style; /* 0 default, 1 long-iso, 2 full-iso, 3 iso, 4 custom */
static unsigned long long max_depth, threshold;
static unsigned long long du_block_size = 1024;
static const char *time_style_fmt;
static const char *files0_from;
static char **exclude_patterns;
static int nexclude, capexclude;
static unsigned long long grand_total;

struct ident {
    dev_t dev;
    ino_t ino;
};

static struct ident *seen_dirs, *seen_files;
static size_t n_seen_dirs, cap_seen_dirs, n_seen_files, cap_seen_files;

static int seen_add(struct ident **arr, size_t *n, size_t *cap, dev_t dev, ino_t ino)
{
    size_t i;
    for (i = 0; i < *n; i++)
        if ((*arr)[i].dev == dev && (*arr)[i].ino == ino) return 1;
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 64;
        *arr = cu_xrealloc(*arr, *cap * sizeof **arr);
    }
    (*arr)[*n].dev = dev;
    (*arr)[*n].ino = ino;
    (*n)++;
    return 0;
}

static char *join_path(const char *dir, const char *name)
{
    size_t dl = strlen(dir), nl = strlen(name);
    int slash = !(dl > 0 && dir[dl - 1] == '/');
    char *p = cu_xmalloc(dl + nl + 2);
    memcpy(p, dir, dl);
    if (slash) p[dl++] = '/';
    memcpy(p + dl, name, nl + 1);
    return p;
}

static unsigned long long parse_size(const char *s, int *ok)
{
    char *end;
    unsigned long long v;
    *ok = 1;
    if (*s < '0' || *s > '9') { *ok = 0; return 0; }
    errno = 0;
    v = strtoull(s, &end, 10);
    if (errno || end == s) { *ok = 0; return 0; }
    if (*end) {
        unsigned long long mult = 1;
        switch (*end) {
        case 'k': case 'K': mult = 1024ULL; break;
        case 'm': case 'M': mult = 1024ULL * 1024; break;
        case 'g': case 'G': mult = 1024ULL * 1024 * 1024; break;
        case 't': case 'T': mult = 1024ULL * 1024 * 1024 * 1024; break;
        default: *ok = 0; return 0;
        }
        v *= mult;
    }
    return v;
}

static void format_human_size(unsigned long long bytes, char *buf, size_t bufsz)
{
    static const char units[] = "KMGTPEZY";
    double d;
    int u = 0;
    if (bytes < 1024) { snprintf(buf, bufsz, "%llu", bytes); return; }
    d = (double)bytes;
    while (d >= 1024.0 && u < 8) { d /= 1024.0; u++; }
    if (d < 10.0) snprintf(buf, bufsz, "%.1f%c", d, units[u - 1]);
    else snprintf(buf, bufsz, "%.0f%c", d, units[u - 1]);
}

static void print_time_field(const struct stat *st)
{
    time_t t = CU_ST_MTIM(st).tv_sec;
    long nsec = CU_ST_MTIM(st).tv_nsec;
    struct tm *tm;
    char tbuf[160], base[96], zone[32];
    if (have_time == 2) {
        t = CU_ST_ATIM(st).tv_sec;
        nsec = CU_ST_ATIM(st).tv_nsec;
    } else if (have_time == 3) {
        t = CU_ST_CTIM(st).tv_sec;
        nsec = CU_ST_CTIM(st).tv_nsec;
    }
    tm = localtime(&t);
    if (!tm) { fputs("?", stdout); return; }
    if (time_field_style == 2) {
        strftime(base, sizeof base, "%Y-%m-%d %H:%M:%S", tm);
        strftime(zone, sizeof zone, "%z", tm);
        snprintf(tbuf, sizeof tbuf, "%s.%09ld %s", base, nsec, zone);
    } else if (time_field_style == 3) {
        time_t now = time(NULL);
        if (t > now + 3600 || now - t > 180L * 24 * 3600)
            strftime(tbuf, sizeof tbuf, "%Y-%m-%d", tm);
        else
            strftime(tbuf, sizeof tbuf, "%m-%d %H:%M", tm);
    } else if (time_field_style == 4 && time_style_fmt) {
        strftime(tbuf, sizeof tbuf, time_style_fmt, tm);
    } else {
        strftime(tbuf, sizeof tbuf, "%Y-%m-%d %H:%M", tm);
    }
    fputs(tbuf, stdout);
}

static void print_size(unsigned long long bytes, const char *path, const struct stat *st, int depth)
{
    unsigned long long bs = du_block_size ? du_block_size : 1024;
    unsigned long long v = bytes;
    char hbuf[32];
    if (have_max_depth && (unsigned long long)depth > max_depth) return;
    if (have_threshold) {
        if (!threshold_neg && v < threshold) return;
        if (threshold_neg && v > threshold) return;
    }
    if (human_flag) format_human_size(v, hbuf, sizeof hbuf);
    else {
        v = bs == 1 ? bytes : (bytes + bs - 1) / bs;
        if (have_threshold) {
            unsigned long long display = v * bs;
            if (!threshold_neg && display < threshold) return;
            if (threshold_neg && display > threshold) return;
        }
        snprintf(hbuf, sizeof hbuf, "%llu", v);
    }
    printf("%s\t", hbuf);
    if (have_time) {
        print_time_field(st);
        putchar('\t');
    }
    fputs(path, stdout);
    putchar(null_flag ? '\0' : '\n');
}

struct frame {
    char *path;
    unsigned long long total;
    char **names;
    size_t nnames;
    size_t idx;
    int top;
    int depth;
    int is_dir;
    struct stat st;
};

/* Open a directory for the walk. Returns 0 when children were collected, or
 * -1 when opendir failed (the directory's own blocks are still counted). */
static int open_frame(struct frame *f, const char *path, unsigned long long own,
                      int top, int depth, const struct stat *st)
{
    DIR *d;
    struct dirent *de;
    char **names = NULL;
    size_t nnames = 0, capnames = 0;

    f->path = cu_xstrdup(path);
    f->total = own;
    f->names = NULL;
    f->nnames = 0;
    f->idx = 0;
    f->top = top;
    f->depth = depth;
    f->is_dir = 1;
    f->st = *st;
    d = opendir(path);
    if (!d) {
        cu_error(0, errno, "%s", path);
        status = 1;
        return -1;
    }
    errno = 0;
    while ((de = readdir(d)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;
        {
            int ii, skip = 0;
            for (ii = 0; ii < nexclude; ii++)
                if (fnmatch(exclude_patterns[ii], de->d_name, 0) == 0) { skip = 1; break; }
            if (skip) continue;
        }
        if (nnames == capnames) {
            capnames = capnames ? capnames * 2 : 16;
            names = cu_xrealloc(names, capnames * sizeof *names);
        }
        names[nnames++] = cu_xstrdup(de->d_name);
    }
    if (errno != 0) {
        cu_error(0, errno, "%s", path);
        status = 1;
    }
    closedir(d);
    f->names = names;
    f->nnames = nnames;
    return 0;
}

static unsigned long long own_bytes(const struct stat *st)
{
    if (apparent_flag) {
        if (S_ISDIR(st->st_mode)) return 0;
        return (unsigned long long)st->st_size;
    }
    return (unsigned long long)st->st_blocks * 512ULL;
}

/* Iterative depth-first du walk for one top-level operand. */
static unsigned long long du_path(const char *root)
{
    struct stat st;
    int follow = (follow_mode == 2) || (follow_mode == 1);
    dev_t rootdev = 0;
    struct frame *stack = NULL;
    size_t nstack = 0, cap = 0;
    unsigned long long root_result = 0;

    if ((follow ? stat(root, &st) : lstat(root, &st)) != 0) {
        cu_error(0, errno, "%s", root);
        status = 1;
        return 0;
    }
    rootdev = st.st_dev;
    if (!S_ISDIR(st.st_mode)) {
        unsigned long long b = own_bytes(&st);
        if (count_links == 0 && st.st_nlink > 1 &&
            seen_add(&seen_files, &n_seen_files, &cap_seen_files, st.st_dev, st.st_ino))
            return 0;
        print_size(b, root, &st, 0);
        return b;
    }
    if (seen_add(&seen_dirs, &n_seen_dirs, &cap_seen_dirs, st.st_dev, st.st_ino))
        return 0;
    {
        struct frame first;
        unsigned long long own = own_bytes(&st);
        int r = open_frame(&first, root, own, 1, 0, &st);
        if (r != 0) {
            print_size(own, root, &st, 0);
            free(first.path);
            free(first.names);
            return own;
        }
        cap = 8;
        stack = cu_xmalloc(cap * sizeof *stack);
        stack[nstack++] = first;
    }

    while (nstack > 0) {
        size_t top = nstack - 1;
        struct frame *f = &stack[top];
        if (f->idx < f->nnames) {
            char *name = f->names[f->idx];
            char *child = join_path(f->path, name);
            struct stat cst;
            int child_follow = (follow_mode == 2);
            int crc;
            int child_depth = f->depth + 1;
            f->names[f->idx] = NULL;
            f->idx++;
            free(name);
            crc = child_follow ? stat(child, &cst) : lstat(child, &cst);
            if (crc != 0) {
                cu_error(0, errno, "%s", child);
                status = 1;
                free(child);
                continue;
            }
            if (xflag && cst.st_dev != rootdev) {
                free(child);
                continue;
            }
            if (S_ISDIR(cst.st_mode)) {
                struct frame nf;
                unsigned long long own = own_bytes(&cst);
                if (seen_add(&seen_dirs, &n_seen_dirs, &cap_seen_dirs,
                             cst.st_dev, cst.st_ino)) {
                    free(child);
                    continue;
                }
                if (open_frame(&nf, child, own, 0, child_depth, &cst) == 0) {
                    if (nstack == cap) {
                        cap *= 2;
                        stack = cu_xrealloc(stack, cap * sizeof *stack);
                    }
                    stack[nstack++] = nf;
                } else {
                    if (!sflag) print_size(own, child, &cst, child_depth);
                    stack[top].total += own;
                }
            } else {
                unsigned long long b = own_bytes(&cst);
                if (count_links == 0 && cst.st_nlink > 1 &&
                    seen_add(&seen_files, &n_seen_files, &cap_seen_files,
                             cst.st_dev, cst.st_ino)) {
                    free(child);
                    continue;
                }
                if (!sflag && aflag)
                    print_size(b, child, &cst, child_depth);
                stack[top].total += b;
            }
            free(child);
            continue;
        }
        {
            struct frame done = stack[top];
            size_t k;
            nstack--;
            if (!sflag || done.top)
                print_size(done.total, done.path, &done.st, done.depth);
            for (k = 0; k < done.nnames; k++) free(done.names[k]);
            free(done.names);
            if (nstack > 0 && !(separate_dirs && done.is_dir))
                stack[nstack - 1].total += done.total;
            if (done.top) root_result = done.total;
            free(done.path);
        }
    }
    free(stack);
    return root_result;
}

static int read_pattern_file(const char *path)
{
    FILE *fp = strcmp(path, "-") == 0 ? stdin : fopen(path, "r");
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    if (!fp) { cu_error(0, errno, "%s", path); return -1; }
    while ((len = getline(&line, &cap, fp)) >= 0) {
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (len == 0) continue;
        if (nexclude == capexclude) {
            capexclude = capexclude ? capexclude * 2 : 8;
            exclude_patterns = cu_xrealloc(exclude_patterns, (size_t)capexclude * sizeof *exclude_patterns);
        }
        exclude_patterns[nexclude++] = cu_xstrdup(line);
    }
    free(line);
    if (fp != stdin) fclose(fp);
    return 0;
}

static int read_files0(char ***out, int *outn)
{
    FILE *fp = strcmp(files0_from, "-") == 0 ? stdin : fopen(files0_from, "r");
    char *buf = NULL, **arr = NULL;
    size_t cap = 0;
    ssize_t len;
    int n = 0, capn = 0;
    if (!fp) { cu_error(0, errno, "%s", files0_from); return -1; }
    while ((len = getdelim(&buf, &cap, '\0', fp)) >= 0) {
        if (len > 0 && buf[len - 1] == '\0') len--;
        if (len == 0) continue;
        if (n == capn) {
            capn = capn ? capn * 2 : 8;
            arr = cu_xrealloc(arr, (size_t)capn * sizeof *arr);
        }
        arr[n++] = cu_xstrndup(buf, (size_t)len);
    }
    free(buf);
    if (fp != stdin) fclose(fp);
    *out = arr;
    *outn = n;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, i, status_files = 0;
    char **file_list = NULL;
    int nfiles = 0;
    int used_files0 = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "asHkLxlbh0PSt:T::E:B:cd:Ae:X:F:")) != -1) {
        switch (opt) {
        case 'a': aflag = 1; break;
        case 'A': apparent_flag = 1; break;
        case 'e':
            if (nexclude == capexclude) {
                capexclude = capexclude ? capexclude * 2 : 8;
                exclude_patterns = cu_xrealloc(exclude_patterns, (size_t)capexclude * sizeof *exclude_patterns);
            }
            exclude_patterns[nexclude++] = cu_xstrdup(optarg);
            break;
        case 'X': if (read_pattern_file(optarg) != 0) return 1; break;
        case 'F': files0_from = optarg; break;
        case 's': sflag = 1; break;
        case 'H': follow_mode = 1; break;
        case 'k': kflag = 1; break;
        case 'L': follow_mode = 2; break;
        case 'P': follow_mode = 0; break;
        case 'x': xflag = 1; break;
        case 'l': count_links = 1; break;
        case 'b': apparent_flag = 1; du_block_size = 1; kflag = 0; block_opt = 1; break;
        case 'h': human_flag = 1; break;
        case '0': null_flag = 1; break;
        case 'S': separate_dirs = 1; break;
        case 'c': total_flag = 1; break;
        case 'B': case 'K': {
            int ok;
            unsigned long long v = parse_size(optarg, &ok);
            if (!ok || v == 0) { cu_error(2, 0, "invalid block size '%s'", optarg); return 2; }
            du_block_size = v;
            kflag = 0;
            block_opt = 1;
            break;
        }
        case 'd': {
            int ok;
            unsigned long long v = parse_size(optarg, &ok);
            if (!ok) { cu_error(2, 0, "invalid maximum depth '%s'", optarg); return 2; }
            max_depth = v;
            have_max_depth = 1;
            break;
        }
        case 't': {
            int neg = 0, ok;
            const char *a = optarg;
            unsigned long long v;
            if (*a == '-') { neg = 1; a++; }
            v = parse_size(a, &ok);
            if (!ok) { cu_error(2, 0, "invalid threshold '%s'", optarg); return 2; }
            threshold = v;
            threshold_neg = neg;
            have_threshold = 1;
            break;
        }
        case 'T': {
            have_time = 1;
            if (optarg) {
                if (strcmp(optarg, "atime") == 0 || strcmp(optarg, "access") == 0 || strcmp(optarg, "use") == 0)
                    have_time = 2;
                else if (strcmp(optarg, "ctime") == 0 || strcmp(optarg, "status") == 0)
                    have_time = 3;
                else if (strcmp(optarg, "mtime") == 0 || strcmp(optarg, "modification") == 0)
                    have_time = 1;
                else { cu_error(2, 0, "invalid argument '%s' for '--time'", optarg); return 2; }
            }
            break;
        }
        case 'E':
            if (strcmp(optarg, "full-iso") == 0) time_field_style = 2;
            else if (strcmp(optarg, "long-iso") == 0) time_field_style = 1;
            else if (strcmp(optarg, "iso") == 0) time_field_style = 3;
            else if (optarg[0] == '+') { time_field_style = 4; time_style_fmt = optarg + 1; }
            else { cu_error(2, 0, "invalid argument '%s' for '--time-style'", optarg); return 2; }
            break;
        default: return 2;
        }
    }
    (void)status_files;
    if (aflag && sflag) {
        cu_error(2, 0, "-a and -s are mutually exclusive");
        return 2;
    }
    if (kflag) du_block_size = 1024;
    else if (block_opt) { /* explicit block size */ }
    else {
        unsigned long long envbs = cu_block_size_env("DU_BLOCK_SIZE");
        if (envbs) du_block_size = envbs;
        else if (getenv("POSIXLY_CORRECT") != NULL) du_block_size = 512;
        else {
#if defined(CU_PROFILE_BSD) || defined(CU_PROFILE_POSIX)
            du_block_size = 512;
#else
            du_block_size = 1024;
#endif
        }
    }
    if (files0_from) {
        if (read_files0(&file_list, &nfiles) != 0) return 1;
        used_files0 = 1;
    } else {
        file_list = argv + optind;
        nfiles = argc - optind;
    }
    if (optind == argc && !used_files0) {
        grand_total += du_path(".");
    } else {
        for (i = 0; i < nfiles; i++)
            grand_total += du_path(file_list[i]);
    }
    if (total_flag) {
        unsigned long long bs = du_block_size ? du_block_size : 1024;
        unsigned long long v = bs == 1 ? grand_total : (grand_total + bs - 1) / bs;
        char hbuf[32];
        if (human_flag) format_human_size(grand_total, hbuf, sizeof hbuf);
        else snprintf(hbuf, sizeof hbuf, "%llu", v);
        printf("%s\t%s%c", hbuf, "total", null_flag ? '\0' : '\n');
    }
    if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
