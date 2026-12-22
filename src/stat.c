#include "cu.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>

static const char *type_name(mode_t m)
{
    if (S_ISREG(m)) return "regular file";
    if (S_ISDIR(m)) return "directory";
    if (S_ISLNK(m)) return "symbolic link";
    if (S_ISCHR(m)) return "character special file";
    if (S_ISBLK(m)) return "block special file";
    if (S_ISFIFO(m)) return "fifo";
    if (S_ISSOCK(m)) return "socket";
    return "weird file";
}

static void time_text(time_t sec, long nsec, char *buf, size_t cap)
{
    struct tm *tm = localtime(&sec);
    char base[64], zone[16];
    if (!tm) { snprintf(buf, cap, "-"); return; }
    strftime(base, sizeof base, "%Y-%m-%d %H:%M:%S", tm);
    strftime(zone, sizeof zone, "%z", tm);
    snprintf(buf, cap, "%s.%09ld %s", base, nsec, zone);
}

#if defined(CU_PROFILE_BSD)
static const char *bsd_timefmt = "%b %e %H:%M:%S %Y";
static void time_bsd_text(time_t sec, char *buf, size_t cap)
{
    struct tm *tm = localtime(&sec);
    if (!tm) { snprintf(buf, cap, "-"); return; }
    if (!strftime(buf, cap, bsd_timefmt, tm))
        snprintf(buf, cap, "-");
}
#endif

static long major_num(unsigned long long dev)
{
#if defined(__linux__)
    return (long)((dev >> 8) & 0xfff) | (long)((dev >> 32) & ~0xfffUL);
#else
    return (long)((dev >> 8) & 0xff);
#endif
}
static long minor_num(unsigned long long dev)
{
#if defined(__linux__)
    return (long)(dev & 0xff) | (long)((dev >> 12) & ~0xffUL);
#else
    return (long)(dev & 0xff);
#endif
}

static void format_stat(const char *fmt, const char *path, const struct stat *st,
                        const char *link, int has_link, int escapes, int auto_nl)
{
    const char *p;
    size_t fl = strlen(fmt);
    for (p = fmt; *p; p++) {
        if (escapes && *p == '\\') {
            p++;
            switch (*p) {
            case 'n': putchar('\n'); break;
            case 't': putchar('\t'); break;
            case 'r': putchar('\r'); break;
            case '\\': putchar('\\'); break;
            default: putchar('\\'); if (*p) putchar(*p); break;
            }
            continue;
        }
        if (*p != '%') { putchar(*p); continue; }
        p++;
        if (!*p) break;
#if defined(CU_PROFILE_BSD)
        if (*p == '#') {
            const char *q = p;
            while (*q == '#' || *q == '+' || *q == '-' || *q == '0') q++;
            if (q[0] == 'X' && q[1] == 'f') {
                fputs("0", stdout);
                p = q + 1;
                continue;
            }
            p++;
            if (!*p) break;
        }
        if (*p == 'S') {
            p++;
            if (!*p) break;
            switch (*p) {
            case 'u': { char *nm = cu_uid_name(st->st_uid); fputs(nm, stdout); free(nm); break; }
            case 'g': { char *nm = cu_gid_name(st->st_gid); fputs(nm, stdout); free(nm); break; }
            case 'm': { char tb[128]; time_bsd_text(CU_ST_MTIM(st).tv_sec, tb, sizeof tb); fputs(tb, stdout); break; }
            case 'a': { char tb[128]; time_bsd_text(CU_ST_ATIM(st).tv_sec, tb, sizeof tb); fputs(tb, stdout); break; }
            case 'c': { char tb[128]; time_bsd_text(CU_ST_CTIM(st).tv_sec, tb, sizeof tb); fputs(tb, stdout); break; }
            case 'B': { char tb[128]; time_bsd_text(0, tb, sizeof tb); fputs(tb, stdout); break; }
            case 'p': { char m[11]; cu_mode_string(st->st_mode, m); fputs(m, stdout); break; }
            default: putchar('%'); putchar('S'); putchar(*p); break;
            }
            continue;
        }
#endif
        switch (*p) {
        case '%': putchar('%'); break;
        case 'n': fputs(path, stdout); break;
        case 'N':
#if defined(CU_PROFILE_BSD)
            fputs(path, stdout);
            if (has_link) printf(" -> %s", link);
#else
            printf("'%s'", path);
            if (has_link) printf(" -> '%s'", link);
#endif
            break;
        case 's': printf("%lld", (long long)st->st_size); break;
        case 'b': printf("%lld", (long long)st->st_blocks); break;
        case 'B': printf("512"); break;
        case 'o': printf("4096"); break;
        case 'f':
#if defined(CU_PROFILE_BSD)
            printf("0");
#else
            printf("%lx", (unsigned long)st->st_mode);
#endif
            break;
        case 'F': fputs(type_name(st->st_mode), stdout); break;
        case 'a':
#if defined(CU_PROFILE_BSD)
            { char tb[128]; time_bsd_text(CU_ST_ATIM(st).tv_sec, tb, sizeof tb); fputs(tb, stdout); }
#else
            printf("%o", (unsigned)(st->st_mode & 07777));
#endif
            break;
#if defined(CU_PROFILE_BSD)
        case 'm': { char tb[128]; time_bsd_text(CU_ST_MTIM(st).tv_sec, tb, sizeof tb); fputs(tb, stdout); break; }
        case 'c': { char tb[128]; time_bsd_text(CU_ST_CTIM(st).tv_sec, tb, sizeof tb); fputs(tb, stdout); break; }
        case 'r': printf("%llu", (unsigned long long)st->st_rdev); break;
        case 'k': printf("%lld", (long long)st->st_blksize); break;
#endif
        case 'A': { char m[11]; cu_mode_string(st->st_mode, m); fputs(m, stdout); break; }
        case 'u': printf("%lu", (unsigned long)st->st_uid); break;
        case 'g': printf("%lu", (unsigned long)st->st_gid); break;
        case 'U': {
            char *n = cu_uid_name(st->st_uid);
            fputs(n, stdout);
            free(n);
            break;
        }
        case 'G': {
            char *n = cu_gid_name(st->st_gid);
            fputs(n, stdout);
            free(n);
            break;
        }
        case 'h': printf("%llu", (unsigned long long)st->st_nlink); break;
        case 'i': printf("%llu", (unsigned long long)st->st_ino); break;
        case 'd': printf("%llu", (unsigned long long)st->st_dev); break;
        case 'D': printf("%llx", (unsigned long long)st->st_dev); break;
        case 't': printf("%lx", (unsigned long)major_num((unsigned long long)st->st_rdev)); break;
        case 'T': printf("%lx", (unsigned long)minor_num((unsigned long long)st->st_rdev)); break;
        case 'X': printf("%lld", (long long)CU_ST_ATIM(st).tv_sec); break;
        case 'Y': printf("%lld", (long long)CU_ST_MTIM(st).tv_sec); break;
        case 'Z': printf("%lld", (long long)CU_ST_CTIM(st).tv_sec); break;
        case 'W': printf("0"); break;
        case 'x': { char tb[128]; time_text(CU_ST_ATIM(st).tv_sec, CU_ST_ATIM(st).tv_nsec, tb, sizeof tb); fputs(tb, stdout); break; }
        case 'y': { char tb[128]; time_text(CU_ST_MTIM(st).tv_sec, CU_ST_MTIM(st).tv_nsec, tb, sizeof tb); fputs(tb, stdout); break; }
#if !defined(CU_PROFILE_BSD)
        case 'z': { char tb[128]; time_text(CU_ST_CTIM(st).tv_sec, CU_ST_CTIM(st).tv_nsec, tb, sizeof tb); fputs(tb, stdout); break; }
#endif
        case 'w': putchar('-'); break;
#if defined(CU_PROFILE_BSD)
        case 'z': printf("%lld", (long long)st->st_size); break;
        case 'l': printf("%llu", (unsigned long long)st->st_nlink); break;
        case 'L': { char m[11]; cu_mode_string(st->st_mode, m); fputs(m, stdout); break; }
        case 'p': printf("%o", (unsigned)(st->st_mode & 07777)); break;
#endif
        default: putchar('%'); putchar(*p); break;
        }
    }
    if (auto_nl && (fl == 0 || fmt[fl - 1] != '\n')) putchar('\n');
}

static void default_stat(const char *path, const struct stat *st, const char *link, int has_link)
{
    char acc[128], mod[128], chg[128], ms[11];
    time_text(CU_ST_ATIM(st).tv_sec, CU_ST_ATIM(st).tv_nsec, acc, sizeof acc);
    time_text(CU_ST_MTIM(st).tv_sec, CU_ST_MTIM(st).tv_nsec, mod, sizeof mod);
    time_text(CU_ST_CTIM(st).tv_sec, CU_ST_CTIM(st).tv_nsec, chg, sizeof chg);
    cu_mode_string(st->st_mode, ms);
    printf("  File: %s", path);
    if (has_link) printf(" -> %s", link);
    putchar('\n');
    printf("  Size: %lld\tBlocks: %lld          IO Block: 4096   %s\n",
           (long long)st->st_size, (long long)st->st_blocks, type_name(st->st_mode));
    printf("Device: %llxh/%llud\tInode: %llu    Links: %llu\n",
           (unsigned long long)st->st_dev, (unsigned long long)st->st_dev,
           (unsigned long long)st->st_ino, (unsigned long long)st->st_nlink);
    {
        char *un = cu_uid_name(st->st_uid);
        char *gn = cu_gid_name(st->st_gid);
        printf("Access: (0%o/%s)  Uid: (%5lu/%8s)   Gid: (%5lu/%8s)\n",
               (unsigned)(st->st_mode & 07777), ms,
               (unsigned long)st->st_uid, un,
               (unsigned long)st->st_gid, gn);
        free(un);
        free(gn);
    }
    printf("Access: %s\nModify: %s\nChange: %s\n Birth: -\n", acc, mod, chg);
}

#if defined(CU_PROFILE_BSD)
static void bsd_ls_line(const char *path, const struct stat *st, const char *link, int has_link)
{
    char ms[11], tbuf[64];
    struct tm *tm;
    char *un = cu_uid_name(st->st_uid), *gn = cu_gid_name(st->st_gid);
    time_t t = CU_ST_MTIM(st).tv_sec;
    cu_mode_string(st->st_mode, ms);
    tm = localtime(&t);
    if (tm) strftime(tbuf, sizeof tbuf, "%b %e %H:%M", tm);
    else snprintf(tbuf, sizeof tbuf, "-");
    printf("%s %3llu %-8s %-8s %8lld %s %s", ms,
           (unsigned long long)st->st_nlink, un, gn,
           (long long)st->st_size, tbuf, path);
    if (has_link) printf(" -> %s", link);
    putchar('\n');
    free(un); free(gn);
}

static void bsd_shell_line(const char *path, const struct stat *st)
{
    printf("st_dev=%llu st_ino=%llu st_mode=%o st_nlink=%llu st_uid=%lu st_gid=%lu ",
           (unsigned long long)st->st_dev, (unsigned long long)st->st_ino,
           (unsigned)(st->st_mode), (unsigned long long)st->st_nlink,
           (unsigned long)st->st_uid, (unsigned long)st->st_gid);
    printf("st_rdev=%llu st_size=%lld st_atime=%lld st_mtime=%lld st_ctime=%lld st_blksize=%lld st_blocks=%lld %s\n",
           (unsigned long long)st->st_rdev, (long long)st->st_size,
           (long long)CU_ST_ATIM(st).tv_sec, (long long)CU_ST_MTIM(st).tv_sec,
           (long long)CU_ST_CTIM(st).tv_sec, (long long)st->st_blksize,
           (long long)st->st_blocks, path);
}

static void bsd_raw_line(const char *path, const struct stat *st)
{
    printf("%llu %llu %o %llu %lu %lu %llu %lld %lld %lld %lld %lld %s\n",
           (unsigned long long)st->st_dev, (unsigned long long)st->st_ino,
           (unsigned)(st->st_mode), (unsigned long long)st->st_nlink,
           (unsigned long)st->st_uid, (unsigned long)st->st_gid,
           (unsigned long long)st->st_rdev, (long long)st->st_size,
           (long long)CU_ST_ATIM(st).tv_sec, (long long)CU_ST_MTIM(st).tv_sec,
           (long long)CU_ST_CTIM(st).tv_sec, (long long)st->st_blocks, path);
}
#endif

static void format_fs(const char *fmt, const char *path, const struct statvfs *v, int auto_nl)
{
    const char *p;
    size_t fl = strlen(fmt);
    for (p = fmt; *p; p++) {
        if (*p != '%') { putchar(*p); continue; }
        p++;
        if (!*p) break;
        switch (*p) {
        case '%': putchar('%'); break;
        case 'n': fputs(path, stdout); break;
        case 'b': printf("%llu", (unsigned long long)v->f_blocks); break;
        case 'f': printf("%llu", (unsigned long long)v->f_bfree); break;
        case 'a': printf("%llu", (unsigned long long)v->f_bavail); break;
        case 's': printf("%lu", (unsigned long)v->f_bsize); break;
        case 'S': printf("%lu", (unsigned long)v->f_frsize); break;
        case 'c': printf("%llu", (unsigned long long)v->f_files); break;
        case 'd': printf("%llu", (unsigned long long)v->f_ffree); break;
        case 'l': printf("%lu", (unsigned long)v->f_namemax); break;
        case 'T': fputs("unknown", stdout); break;
        case 't': printf("0"); break;
        default: putchar('%'); putchar(*p); break;
        }
    }
    if (auto_nl && (fl == 0 || fmt[fl - 1] != '\n')) putchar('\n');
}

int main(int argc, char **argv)
{
    int opt, follow = 0, fsmode = 0, terse = 0, status = 0, i;
    int fmt_escapes = 0, fmt_auto = 1;
    const char *fmt = NULL;

    cu_init(argv[0]);
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--") == 0) break;
        if (strncmp(argv[i], "--printf=", 9) == 0) {
            fmt = argv[i] + 9;
            fmt_escapes = 1;
            fmt_auto = 0;
            memmove(&argv[i], &argv[i + 1], (size_t)(argc - i) * sizeof *argv);
            argc--;
            i--;
        } else if (strncmp(argv[i], "--format=", 9) == 0) {
            fmt = argv[i] + 9;
            fmt_escapes = 0;
            fmt_auto = 1;
            memmove(&argv[i], &argv[i + 1], (size_t)(argc - i) * sizeof *argv);
            argc--;
            i--;
        }
    }
#if defined(CU_PROFILE_BSD)
    {
        int bsd_ls = 0, bsd_shell = 0, bsd_raw = 0, bsd_x = 0, no_nl = 0, quiet = 0;
        while ((opt = getopt(argc, argv, "f:lLnqrsxt:K:")) != -1) {
            switch (opt) {
            case 'K': /* --cached=MODE: accepted */ break;
            case 'f': fmt = optarg; fmt_escapes = 1; fmt_auto = 1; break;
            case 'l': bsd_ls = 1; break;
            case 'L': follow = 1; break;
            case 'n': no_nl = 1; break;
            case 'q': quiet = 1; break;
            case 'r': bsd_raw = 1; break;
            case 's': bsd_shell = 1; break;
            case 'x': bsd_x = 1; break;
            case 't': bsd_timefmt = optarg; break;
            default: return 2;
            }
        }
        if (no_nl) fmt_auto = 0;
        if (optind == argc) { if (!quiet) cu_error(2, 0, "missing operand"); return 2; }
        for (i = optind; i < argc; i++) {
            const char *path = argv[i];
            struct stat st;
            char *link = NULL;
            int has_link = 0;
            if (follow ? stat(path, &st) != 0 : lstat(path, &st) != 0) {
                if (!quiet) cu_error(0, errno, "cannot stat '%s'", path);
                status = 1;
                continue;
            }
            if (!follow && S_ISLNK(st.st_mode)) {
                size_t cap = 256;
                for (;;) {
                    ssize_t n;
                    link = cu_xmalloc(cap);
                    n = readlink(path, link, cap);
                    if (n < 0) { free(link); link = NULL; break; }
                    if ((size_t)n < cap) { link[n] = '\0'; has_link = 1; break; }
                    free(link); link = NULL;
                    if (cap > 1048576) break;
                    cap *= 2;
                }
            }
            if (bsd_ls) bsd_ls_line(path, &st, link, has_link);
            else if (bsd_shell) bsd_shell_line(path, &st);
            else if (bsd_raw) bsd_raw_line(path, &st);
            else if (fmt) format_stat(fmt, path, &st, link, has_link, fmt_escapes, fmt_auto);
            else if (bsd_x) default_stat(path, &st, link, has_link);
            else format_stat("%d %i %Sp %l %Su %Sg %r %z \"%Sa\" \"%Sm\" \"%Sc\" \"%SB\" %k %b %#Xf %N",
                             path, &st, link, has_link, 0, fmt_auto);
            free(link);
        }
        if (fflush(stdout) != 0 || ferror(stdout)) {
            if (!quiet) cu_error(0, errno, "write error");
            status = 1;
        }
        (void)fsmode; (void)terse; (void)bsd_x;
        return status;
    }
#else
    while ((opt = getopt(argc, argv, "c:fLtK:")) != -1) {
        switch (opt) {
        case 'K': /* --cached=MODE: accepted */ break;
        case 'c': fmt = optarg; fmt_escapes = 0; fmt_auto = 1; break;
        case 'f': fsmode = 1; break;
        case 'L': follow = 1; break;
        case 't': terse = 1; break;
        default: return 2;
        }
    }
#endif
    if (optind == argc) { cu_error(2, 0, "missing operand"); return 2; }
    for (i = optind; i < argc; i++) {
        const char *path = argv[i];
        if (fsmode) {
            struct statvfs v;
            if (statvfs(path, &v) != 0) {
                cu_error(0, errno, "cannot read file system information for '%s'", path);
                status = 1;
                continue;
            }
            if (fmt) format_fs(fmt, path, &v, fmt_auto);
            else if (terse) format_fs("%n %b %f %a %s %S %c %d %l %T\n", path, &v, 0);
            else {
                printf("  File: \"%s\"\n    ID: %llx Namelen: %lu Type: unknown\n",
                       path, (unsigned long long)v.f_fsid, (unsigned long)v.f_namemax);
                printf("Block size: %lu Fundamental block size: %lu\n",
                       (unsigned long)v.f_bsize, (unsigned long)v.f_frsize);
                printf("Blocks: Total: %llu Free: %llu Available: %llu\n",
                       (unsigned long long)v.f_blocks, (unsigned long long)v.f_bfree,
                       (unsigned long long)v.f_bavail);
                printf("Inodes: Total: %llu Free: %llu\n",
                       (unsigned long long)v.f_files, (unsigned long long)v.f_ffree);
            }
            continue;
        }
        {
            struct stat st;
            char *link = NULL;
            int has_link = 0;
            if (follow) {
                if (stat(path, &st) != 0) {
                    cu_error(0, errno, "cannot stat '%s'", path);
                    status = 1;
                    continue;
                }
            } else {
                if (lstat(path, &st) != 0) {
                    cu_error(0, errno, "cannot stat '%s'", path);
                    status = 1;
                    continue;
                }
                if (S_ISLNK(st.st_mode)) {
                    size_t cap = 256;
                    for (;;) {
                        ssize_t n;
                        link = cu_xmalloc(cap);
                        n = readlink(path, link, cap);
                        if (n < 0) { free(link); link = NULL; break; }
                        if ((size_t)n < cap) { link[n] = '\0'; has_link = 1; break; }
                        free(link);
                        link = NULL;
                        if (cap > 1048576) break;
                        cap *= 2;
                    }
                }
            }
            if (fmt) format_stat(fmt, path, &st, link, has_link, fmt_escapes, fmt_auto);
            else if (terse) {
                char ms[11];
                cu_mode_string(st.st_mode, ms);
                printf("%s %lld %lld %lx %lu %lu %llx %llu %llu %lx %lx %lld %lld %lld 0 4096\n",
                       path, (long long)st.st_size, (long long)st.st_blocks,
                       (unsigned long)st.st_mode, (unsigned long)st.st_uid,
                       (unsigned long)st.st_gid, (unsigned long long)st.st_dev,
                       (unsigned long long)st.st_ino, (unsigned long long)st.st_nlink,
                       (unsigned long)major_num((unsigned long long)st.st_rdev),
                       (unsigned long)minor_num((unsigned long long)st.st_rdev),
                       (long long)CU_ST_ATIM(&st).tv_sec,
                       (long long)CU_ST_MTIM(&st).tv_sec,
                       (long long)CU_ST_CTIM(&st).tv_sec);
                (void)ms;
            } else {
                default_stat(path, &st, link, has_link);
            }
            free(link);
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
