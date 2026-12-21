#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <grp.h>
#include <locale.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if defined(__linux__) || defined(__GLIBC__)
#include <sys/sysmacros.h>
#endif
#include <time.h>
#include <unistd.h>
#ifdef TIOCGWINSZ
#include <sys/ioctl.h>
#endif
#include <wchar.h>

static int opt_a, opt_A, opt_l, opt_d, opt_R, opt_r, opt_t, opt_S;
static int opt_s, opt_i, opt_F, opt_p, opt_n, opt_g, opt_o, opt_q;
static int opt_f, opt_k, opt_H, opt_L;
static int format_mode;
struct devino { dev_t dev; ino_t ino; };
static struct devino *anc;
static size_t nanc, capanc;
static int in_anc(dev_t dev, ino_t ino)
{
    size_t k;
    for (k = 0; k < nanc; k++)
        if (anc[k].dev == dev && anc[k].ino == ino) return 1;
    return 0;
} /* 0 default, '1', 'C', 'x', 'm' */
static int time_field;  /* 0 mtime, 1 atime, 2 ctime */
static int status;

struct entry {
    char *name;
    char *path;
    struct stat st;
    int ok;
};

static int long_mode(void) { return opt_l || opt_n || opt_g || opt_o; }

/* Portable major/minor decoding. Linux glibc/musl expose major()/minor()
 * through <sys/sysmacros.h>; the BSDs and macOS keep their own dev_t layouts. */
static unsigned long dev_major(dev_t d)
{
#if defined(__linux__) || defined(__GLIBC__)
    return (unsigned long)major(d);
#elif defined(__APPLE__)
    return (unsigned long)(((unsigned long long)d >> 24) & 0xff);
#elif defined(__FreeBSD__)
    return (unsigned long)((((unsigned long long)d >> 32) & 0xffffff00ULL) |
                           (((unsigned long long)d >> 8) & 0xffULL));
#else
    return (unsigned long)(((unsigned long long)d >> 8) & 0xff);
#endif
}

static unsigned long dev_minor(dev_t d)
{
#if defined(__linux__) || defined(__GLIBC__)
    return (unsigned long)minor(d);
#elif defined(__APPLE__)
    return (unsigned long)((unsigned long long)d & 0xffffff);
#elif defined(__FreeBSD__)
    return (unsigned long)((((unsigned long long)d >> 24) & 0xff00ULL) |
                           ((unsigned long long)d & 0xffff00ffULL));
#else
    return (unsigned long)((unsigned long long)d & 0xffffff);
#endif
}

static int char_width(wchar_t wc)
{
    int w = wcwidth(wc);
    return w < 0 ? 1 : w;
}

/* Display width of a name in the current locale, in terminal columns. */
static size_t display_width(const char *s)
{
    mbstate_t st;
    size_t left = strlen(s), total = 0;
    memset(&st, 0, sizeof st);
    while (left > 0) {
        wchar_t wc;
        size_t n = mbrtowc(&wc, s, left, &st);
        if (n == 0) break;
        if (n == (size_t)-1 || n == (size_t)-2) {
            memset(&st, 0, sizeof st);
            total++;
            s++;
            left--;
            continue;
        }
        total += (size_t)char_width(wc);
        s += n;
        left -= n;
    }
    return total;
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

static time_t entry_time(const struct stat *st)
{
    if (time_field == 1) return CU_ST_ATIM(st).tv_sec;
    if (time_field == 2) return st->st_ctime;
    return CU_ST_MTIM(st).tv_sec;
}

static int name_compare(const char *a, const char *b)
{
    int r = strcoll(a, b);
    return (r > 0) - (r < 0);
}

static int entry_cmp(const void *va, const void *vb)
{
    const struct entry *a = va, *b = vb;
    int r = 0;
    if (opt_t) {
        time_t ta = a->ok ? entry_time(&a->st) : 0;
        time_t tb = b->ok ? entry_time(&b->st) : 0;
        if (ta != tb) r = ta > tb ? -1 : 1;
    } else if (opt_S) {
        if (a->ok && b->ok && a->st.st_size != b->st.st_size)
            r = a->st.st_size > b->st.st_size ? -1 : 1;
    }
    if (r == 0) r = name_compare(a->name, b->name);
    return opt_r ? -r : r;
}

static char *display_name(const struct entry *e)
{
    size_t n = strlen(e->name);
    char *out;
    const char *suffix = "";
    if (opt_q) {
        size_t k;
        out = cu_xmalloc(n * 4 + 4);
        {
            size_t w = 0;
            for (k = 0; k < n; k++) {
                unsigned char c = (unsigned char)e->name[k];
                if (c >= 0x20 && c < 0x7f) out[w++] = e->name[k];
                else out[w++] = '?';
            }
            out[w] = '\0';
        }
    } else {
        out = cu_xstrdup(e->name);
    }
    if (e->ok) {
        if (opt_F) {
            if (S_ISDIR(e->st.st_mode)) suffix = "/";
            else if (S_ISLNK(e->st.st_mode)) suffix = "@";
            else if (S_ISFIFO(e->st.st_mode)) suffix = "|";
            else if (S_ISSOCK(e->st.st_mode)) suffix = "=";
            else if (S_ISREG(e->st.st_mode) && (e->st.st_mode & 0111)) suffix = "*";
        } else if (opt_p) {
            if (S_ISDIR(e->st.st_mode)) suffix = "/";
        }
    }
    if (*suffix) {
        out = cu_xrealloc(out, strlen(out) + 2);
        strcat(out, suffix);
    }
    return out;
}

static void put_spaces(int n) { while (n-- > 0) putchar(' '); }

static unsigned long long blocks_of(const struct stat *st)
{
    unsigned long long b = (unsigned long long)st->st_blocks;
    if (opt_k) b = (b + 1) / 2;
    return b;
}

static int num_digits(unsigned long long v)
{
    int d = 1;
    while (v >= 10) { v /= 10; d++; }
    return d;
}

static void print_list(struct entry *ents, size_t n, int show_total)
{
    size_t k;
    int width_i = 1, width_s = 1, width_link = 1, width_owner = 1, width_group = 1, width_size = 1;
    int show_owner = !opt_g;
    int show_group = !opt_o;
    int lm = long_mode();
    int display_len_max = 1;

    if (n == 0) return;
    if (!opt_f) qsort(ents, n, sizeof *ents, entry_cmp);

    for (k = 0; k < n; k++) {
        struct entry *e = &ents[k];
        int d;
        if (!e->ok) continue;
        if (opt_i) { d = num_digits((unsigned long long)e->st.st_ino); if (d > width_i) width_i = d; }
        if (opt_s) { d = num_digits(blocks_of(&e->st)); if (d > width_s) width_s = d; }
        if (lm) {
            d = num_digits((unsigned long long)e->st.st_nlink); if (d > width_link) width_link = d;
            if (show_owner) {
                const char *nm;
                char tmp[32];
                if (opt_n) { snprintf(tmp, sizeof tmp, "%lu", (unsigned long)e->st.st_uid); nm = tmp; }
                else nm = cu_uid_name(e->st.st_uid);
                d = (int)strlen(nm); if (d > width_owner) width_owner = d;
            }
            if (show_group) {
                const char *nm;
                char tmp[32];
                if (opt_n) { snprintf(tmp, sizeof tmp, "%lu", (unsigned long)e->st.st_gid); nm = tmp; }
                else nm = cu_gid_name(e->st.st_gid);
                d = (int)strlen(nm); if (d > width_group) width_group = d;
            }
            if (S_ISCHR(e->st.st_mode) || S_ISBLK(e->st.st_mode)) {
                char tmp[64];
                snprintf(tmp, sizeof tmp, "%lu, %lu",
                         dev_major(e->st.st_rdev), dev_minor(e->st.st_rdev));
                d = (int)strlen(tmp);
            } else {
                d = num_digits((unsigned long long)e->st.st_size);
            }
            if (d > width_size) width_size = d;
        }
    }

    if (lm) {
        unsigned long long totale = 0;
        for (k = 0; k < n; k++) if (ents[k].ok) totale += (unsigned long long)ents[k].st.st_blocks;
        if (show_total && !opt_d) printf("total %llu\n", opt_k ? (totale + 1) / 2 : totale / 2);
    }

    if (lm) {
        for (k = 0; k < n; k++) {
            struct entry *e = &ents[k];
            char modebuf[11];
            char *dn;
            if (opt_i) printf("%*llu ", width_i, (unsigned long long)(e->ok ? e->st.st_ino : 0));
            if (opt_s) printf("%*llu ", width_s, e->ok ? blocks_of(&e->st) : 0ULL);
            dn = display_name(e);
            if (!e->ok) {
                printf("?--------- %*s %-*s %-*s %*s ???????????? %s\n",
                       width_link, "?", width_owner, "?", width_group, "?", width_size, "?", dn);
                free(dn);
                continue;
            }
            cu_mode_string(e->st.st_mode, modebuf);
            printf("%s %*lu ", modebuf, width_link, (unsigned long)e->st.st_nlink);
            if (show_owner) {
                char tmp[32];
                const char *nm = opt_n ? (snprintf(tmp, sizeof tmp, "%lu", (unsigned long)e->st.st_uid), tmp)
                                       : cu_uid_name(e->st.st_uid);
                printf("%-*s ", width_owner, nm);
            }
            if (show_group) {
                char tmp[32];
                const char *nm = opt_n ? (snprintf(tmp, sizeof tmp, "%lu", (unsigned long)e->st.st_gid), tmp)
                                       : cu_gid_name(e->st.st_gid);
                printf("%-*s ", width_group, nm);
            }
            if (S_ISCHR(e->st.st_mode) || S_ISBLK(e->st.st_mode)) {
                char tmp[64];
                snprintf(tmp, sizeof tmp, "%lu, %lu",
                         dev_major(e->st.st_rdev), dev_minor(e->st.st_rdev));
                printf("%*s ", width_size, tmp);
            } else {
                printf("%*llu ", width_size, (unsigned long long)e->st.st_size);
            }
            {
                time_t t = entry_time(&e->st);
                time_t now = time(NULL);
                struct tm *tm = localtime(&t);
                char tbuf[32];
                if (tm) {
                    if (t > now + 3600 || now - t > 180L * 24 * 3600)
                        strftime(tbuf, sizeof tbuf, "%b %e  %Y", tm);
                    else
                        strftime(tbuf, sizeof tbuf, "%b %e %H:%M", tm);
                } else strcpy(tbuf, "?");
                printf("%s %s", tbuf, dn);
            }
            if (S_ISLNK(e->st.st_mode)) {
                char *target;
                size_t cap = 256;
                for (;;) {
                    ssize_t r;
                    target = cu_xmalloc(cap);
                    r = readlink(e->path, target, cap);
                    if (r < 0) { free(target); target = NULL; break; }
                    if ((size_t)r < cap) { target[r] = '\0'; break; }
                    free(target); cap *= 2;
                }
                if (target) {
                    printf(" -> %s", target);
                    free(target);
                }
            }
            putchar('\n');
            free(dn);
        }
        return;
    }

    if (format_mode == 'm') {
        for (k = 0; k < n; k++) {
            char *dn = display_name(&ents[k]);
            if (k > 0) fputs(", ", stdout);
            fputs(dn, stdout);
            free(dn);
        }
        putchar('\n');
        return;
    }

    if (format_mode == 'C' || format_mode == 'x') {
        char **names = cu_xmalloc(n * sizeof *names);
        int width = 80;
        int cols, rows, c, r;
        const char *cols_env = getenv("COLUMNS");
#ifdef TIOCGWINSZ
        {
            struct winsize ws;
            if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
                width = ws.ws_col;
        }
#endif
        if (cols_env && atoi(cols_env) > 0) width = atoi(cols_env);
        for (k = 0; k < n; k++) {
            names[k] = display_name(&ents[k]);
            if ((int)display_width(names[k]) > display_len_max)
                display_len_max = (int)display_width(names[k]);
        }
        cols = width / (display_len_max + 2);
        if (cols < 1) cols = 1;
        if ((size_t)cols > n) cols = (int)n;
        rows = ((int)n + cols - 1) / cols;
        for (r = 0; r < rows; r++) {
            int last_col = -1;
            for (c = 0; c < cols; c++) {
                size_t idx = (format_mode == 'C') ? (size_t)c * (size_t)rows + (size_t)r
                                                  : (size_t)r * (size_t)cols + (size_t)c;
                if (idx < n) last_col = c;
            }
            if (last_col < 0) continue;
            for (c = 0; c <= last_col; c++) {
                size_t idx = (format_mode == 'C') ? (size_t)c * (size_t)rows + (size_t)r
                                                  : (size_t)r * (size_t)cols + (size_t)c;
                if (idx >= n) continue;
                fputs(names[idx], stdout);
                if (c < last_col) put_spaces(display_len_max + 2 - (int)display_width(names[idx]));
            }
            putchar('\n');
        }
        for (k = 0; k < n; k++) free(names[k]);
        free(names);
        return;
    }

    for (k = 0; k < n; k++) {
        char *dn = display_name(&ents[k]);
        if (opt_i) printf("%*llu ", width_i, (unsigned long long)(ents[k].ok ? ents[k].st.st_ino : 0));
        if (opt_s) printf("%*llu ", width_s, ents[k].ok ? blocks_of(&ents[k].st) : 0ULL);
        fputs(dn, stdout);
        putchar('\n');
        free(dn);
    }
}

static int stat_for(const char *path, struct stat *st, int follow)
{
    return follow ? stat(path, st) : lstat(path, st);
}

static void list_dir(const char *path, int print_header, int *first_block)
{
    DIR *d;
    struct dirent *de;
    struct entry *ents = NULL;
    size_t n = 0, cap = 0;
    size_t k;
    char **subdirs = NULL;
    size_t nsub = 0, subcap = 0;
    struct stat dst;

    if (stat(path, &dst) == 0) {
        if (in_anc(dst.st_dev, dst.st_ino)) {
            cu_error(0, ELOOP, "cannot open directory '%s': cyclic symbolic link", path);
            status = 1;
            return;
        }
        if (nanc == capanc) {
            capanc = capanc ? capanc * 2 : 16;
            anc = cu_xrealloc(anc, capanc * sizeof *anc);
        }
        anc[nanc].dev = dst.st_dev;
        anc[nanc].ino = dst.st_ino;
        nanc++;
    }
    d = opendir(path);
    if (!d) {
        cu_error(0, errno, "cannot open directory '%s'", path);
        status = 1;
        if (nanc > 0) nanc--;
        return;
    }
    if (print_header) {
        if (!*first_block) putchar('\n');
        printf("%s:\n", path);
        *first_block = 0;
    }
    errno = 0;
    while ((de = readdir(d)) != NULL) {
        struct entry e;
        int saved_errno;
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) {
            if (!opt_a) continue;
        } else if (de->d_name[0] == '.' && !opt_a && !opt_A) {
            continue;
        }
        memset(&e, 0, sizeof e);
        e.name = cu_xstrdup(de->d_name);
        e.path = join_path(path, de->d_name);
        e.ok = (stat_for(e.path, &e.st, opt_L) == 0);
        if (!e.ok) {
            cu_error(0, errno, "%s", e.path);
            status = 1;
        }
        saved_errno = errno;
        if (n == cap) {
            cap = cap ? cap * 2 : 64;
            ents = cu_xrealloc(ents, cap * sizeof *ents);
        }
        ents[n++] = e;
        errno = saved_errno;
    }
    if (errno != 0) {
        cu_error(0, errno, "reading directory '%s'", path);
        status = 1;
    }
    closedir(d);
    if (!opt_f && n > 0) qsort(ents, n, sizeof *ents, entry_cmp);
    print_list(ents, n, 1);
    if (opt_R) {
        for (k = 0; k < n; k++) {
            if (!ents[k].ok || !S_ISDIR(ents[k].st.st_mode)) continue;
            if (strcmp(ents[k].name, ".") == 0 || strcmp(ents[k].name, "..") == 0) continue;
            if (nsub == subcap) {
                subcap = subcap ? subcap * 2 : 16;
                subdirs = cu_xrealloc(subdirs, subcap * sizeof *subdirs);
            }
            subdirs[nsub++] = cu_xstrdup(ents[k].path);
        }
    }
    for (k = 0; k < n; k++) {
        free(ents[k].name);
        free(ents[k].path);
    }
    free(ents);
    for (k = 0; k < nsub; k++) {
        list_dir(subdirs[k], 1, first_block);
        free(subdirs[k]);
    }
    free(subdirs);
    if (nanc > 0) nanc--;
}

int main(int argc, char **argv)
{
    int opt, i;
    int first_block = 1;
    int longf;

    cu_init(argv[0]);
    setlocale(LC_ALL, "");
    while ((opt = getopt(argc, argv, "aA1lCxdRrSsFipHknLgotucfmq")) != -1) {
        switch (opt) {
        case 'a': opt_a = 1; break;
        case 'A': opt_A = 1; break;
        case '1': format_mode = '1'; break;
        case 'l': opt_l = 1; break;
        case 'C': format_mode = 'C'; break;
        case 'x': format_mode = 'x'; break;
        case 'm': format_mode = 'm'; break;
        case 'd': opt_d = 1; break;
        case 'R': opt_R = 1; break;
        case 'r': opt_r = 1; break;
        case 't': opt_t = 1; break;
        case 'S': opt_S = 1; break;
        case 's': opt_s = 1; break;
        case 'F': opt_F = 1; break;
        case 'i': opt_i = 1; break;
        case 'p': opt_p = 1; break;
        case 'H': opt_H = 1; break;
        case 'L': opt_L = 1; break;
        case 'k': opt_k = 1; break;
        case 'n': opt_n = 1; break;
        case 'g': opt_g = 1; break;
        case 'o': opt_o = 1; break;
        case 'q': opt_q = 1; break;
        case 'f': opt_f = 1; opt_a = 1; break;
        case 'u': time_field = 1; break;
        case 'c': time_field = 2; break;
        default: return 2;
        }
    }
    longf = long_mode();
    if (format_mode == 0 && !longf) format_mode = isatty(STDOUT_FILENO) ? 'C' : '1';
    if (argc - optind == 0) {
        static char *dot_args[] = { ".", NULL };
        argv = dot_args;
        argc = 1;
        optind = 0;
    }
    {
        int nops = argc - optind;
        struct entry *files = NULL;
        size_t nfiles = 0, filecap = 0;
        char **dirs = NULL;
        size_t ndirs = 0, dircap = 0;

        for (i = optind; i < argc; i++) {
            const char *arg = argv[i];
            struct stat st;
            int follow = opt_L || opt_H;
            int is_dir = 0;
            int ok = (stat_for(arg, &st, follow) == 0);
            if (opt_d) {
                struct entry e;
                memset(&e, 0, sizeof e);
                e.name = cu_xstrdup(arg);
                e.path = cu_xstrdup(arg);
                e.ok = (stat_for(arg, &e.st, follow) == 0);
                if (!e.ok) { cu_error(0, errno, "%s", arg); status = 1; }
                if (nfiles == filecap) { filecap = filecap ? filecap * 2 : 16; files = cu_xrealloc(files, filecap * sizeof *files); }
                files[nfiles++] = e;
                continue;
            }
            if (!ok) {
                /* Try lstat: dangling symlink is still a file entry. */
                if (follow && lstat(arg, &st) == 0) {
                    ok = 1;
                }
            }
            if (!ok) {
                cu_error(0, errno, "%s", arg);
                status = 1;
                continue;
            }
            if (S_ISDIR(st.st_mode)) {
                is_dir = 1;
            } else if (S_ISLNK(st.st_mode) && !longf) {
                struct stat tgt;
                if (stat(arg, &tgt) == 0 && S_ISDIR(tgt.st_mode)) is_dir = 1;
            }
            if (is_dir) {
                if (ndirs == dircap) { dircap = dircap ? dircap * 2 : 8; dirs = cu_xrealloc(dirs, dircap * sizeof *dirs); }
                dirs[ndirs++] = cu_xstrdup(arg);
            } else {
                struct entry e;
                memset(&e, 0, sizeof e);
                e.name = cu_xstrdup(arg);
                e.path = cu_xstrdup(arg);
                e.ok = (stat_for(arg, &e.st, follow) == 0);
                if (!e.ok && lstat(arg, &e.st) == 0) e.ok = 1;
                if (!e.ok) { cu_error(0, errno, "%s", arg); status = 1; free(e.name); free(e.path); continue; }
                if (nfiles == filecap) { filecap = filecap ? filecap * 2 : 16; files = cu_xrealloc(files, filecap * sizeof *files); }
                files[nfiles++] = e;
            }
        }
        if (nfiles > 0) {
            print_list(files, nfiles, 0);
            first_block = 0;
            for (i = 0; i < (int)nfiles; i++) { free(files[i].name); free(files[i].path); }
        }
        free(files);
        for (i = 0; i < (int)ndirs; i++) {
            int header = (nops > 1) || opt_R;
            list_dir(dirs[i], header, &first_block);
            free(dirs[i]);
        }
        free(dirs);
    }
    free(anc);
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    return status;
}
