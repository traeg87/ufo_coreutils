#include "cu.h"

#include <dirent.h>
#include <errno.h>
#include <fnmatch.h>
#include <grp.h>
#include <limits.h>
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
#if defined(__linux__)
#include <sys/xattr.h>
#endif
#ifdef TIOCGWINSZ
#include <sys/ioctl.h>
#endif
#include <wchar.h>

#include "ls_colors_default.h"

static int opt_a, opt_A, opt_l, opt_d, opt_R, opt_r, opt_t, opt_S;
static int opt_s, opt_i, opt_F, opt_p, opt_n, opt_g, opt_o, opt_q;
static int opt_f, opt_k, opt_H, opt_L;
static int opt_human, opt_ignore_backups, opt_ext, opt_ver;
static int opt_width_set;
static int opt_time_style;
static const char *opt_time_style_fmt;
static char *ignore_patterns[32];
static int nignore_patterns;
static unsigned long long ls_block_size = 1024;
/* QUOTING_STYLE: 0 literal, 1 shell, 2 shell-always, 3 shell-escape,
 * 4 shell-escape-always, 5 c, 6 escape, 7 locale. */
static int quoting_style;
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

struct color_rule { char key[128]; char val[256]; };
static struct color_rule *crules;
static size_t ncrules, capcrules;
static int color_on;

static void add_color_rule(const char *key, const char *val)
{
    if (ncrules == capcrules) {
        capcrules = capcrules ? capcrules * 2 : 64;
        crules = cu_xrealloc(crules, capcrules * sizeof *crules);
    }
    snprintf(crules[ncrules].key, sizeof crules[ncrules].key, "%s", key);
    snprintf(crules[ncrules].val, sizeof crules[ncrules].val, "%s", val);
    ncrules++;
}

static void parse_color_rules(const char *src)
{
    char *copy = cu_xstrdup(src), *p = copy;
    while (*p) {
        char *ent = p;
        char *colon = strchr(p, ':');
        char *eq;
        if (colon) { *colon = '\0'; p = colon + 1; }
        else p += strlen(p);
        eq = strchr(ent, '=');
        if (!eq) continue;
        *eq = '\0';
        add_color_rule(ent, eq + 1);
    }
    free(copy);
}

static void init_colors(void)
{
    const char *src = getenv("LS_COLORS");
    parse_color_rules(ls_default_colors);
    if (src) parse_color_rules(src);
}

static const char *color_rule(const char *key)
{
    size_t i;
    for (i = ncrules; i > 0; i--)
        if (strcmp(crules[i - 1].key, key) == 0) return crules[i - 1].val;
    return NULL;
}

static const char *color_ext(const char *name)
{
    size_t i;
    for (i = ncrules; i > 0; i--) {
        const char *key = crules[i - 1].key;
        if (key[0] == '*' && fnmatch(key, name, 0) == 0)
            return crules[i - 1].val;
    }
    return NULL;
}

static const char *color_for_stat(const char *name, const struct stat *st, int ok)
{
    mode_t m = st->st_mode;
    const char *c;
    if (!ok) {
        c = color_rule("or");
        if (c && *c) return c;
        return color_rule("mi");
    }
    if (S_ISLNK(m)) return color_rule("ln");
    if (S_ISDIR(m)) {
        int ow = (m & S_IWOTH) != 0, sticky = (m & S_ISVTX) != 0;
        if (sticky && ow) c = color_rule("tw");
        else if (ow) c = color_rule("ow");
        else if (sticky) c = color_rule("st");
        else c = color_rule("di");
        return c;
    }
    if (S_ISFIFO(m)) return color_rule("pi");
    if (S_ISSOCK(m)) return color_rule("so");
    if (S_ISBLK(m)) return color_rule("bd");
    if (S_ISCHR(m)) return color_rule("cd");
    if (S_ISREG(m)) {
        if (m & S_ISUID) { c = color_rule("su"); if (c) return c; }
        if (m & S_ISGID) { c = color_rule("sg"); if (c) return c; }
        if (m & 0111) { c = color_rule("ex"); if (c) return c; }
        if (st->st_nlink > 1) { c = color_rule("mh"); if (c) return c; }
        c = color_ext(name);
        if (c) return c;
        c = color_rule("fi");
        if (c) return c;
        return color_rule("no");
    }
    return NULL;
}

static const char *color_for_entry(const struct entry *e)
{
    if (!color_on) return NULL;
    if (!e->ok) return color_for_stat(e->name, &e->st, 0);
    if (S_ISLNK(e->st.st_mode)) {
        struct stat tst;
        if (stat(e->path, &tst) != 0) {
            const char *c = color_rule("or");
            if (c && *c) return c;
            return color_rule("ln");
        }
        return color_rule("ln");
    }
    return color_for_stat(e->name, &e->st, 1);
}

static int color_started;

static void color_begin(const char *code)
{
    if (!color_started) {
        fputs("\033[0m", stdout);
        color_started = 1;
    }
    printf("\033[%sm", code);
}

static void print_colored_name(const struct entry *e, const char *s)
{
    const char *code = color_for_entry(e);
    if (code && *code) {
        color_begin(code);
        fputs(s, stdout);
        fputs("\033[0m", stdout);
    } else fputs(s, stdout);
}

static const char *color_for_target(const struct entry *e, const char *target,
                                    struct stat *st, char **path_out)
{
    char *tp;
    const char *slash = strrchr(e->path, '/');
    if (target[0] == '/') tp = cu_xstrdup(target);
    else if (slash) {
        size_t dl = (size_t)(slash - e->path + 1);
        tp = cu_xmalloc(dl + strlen(target) + 1);
        memcpy(tp, e->path, dl);
        strcpy(tp + dl, target);
    } else tp = cu_xstrdup(target);
    *path_out = tp;
    if (stat(tp, st) != 0) {
        const char *c = color_rule("or");
        if (c && *c) return c;
        c = color_rule("mi");
        if (c && *c) return c;
        return color_rule("ln");
    }
    return color_for_stat(target, st, 1);
}

static int long_mode(void) { return opt_l || opt_n || opt_g || opt_o; }

static char mode_indicator(const char *path)
{
#if defined(__linux__)
    char buf[256];
    ssize_t n = lgetxattr(path, "system.posix_acl_access", buf, sizeof buf);
    if (n > 0) return '+';
#if !defined(CU_PROFILE_BSD) && !defined(CU_PROFILE_POSIX)
    n = lgetxattr(path, "security.selinux", buf, sizeof buf);
    if (n > 0) return '.';
#endif
#else
    (void)path;
#endif
    return '\0';
}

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
    } else if (opt_ext) {
        const char *ea = strrchr(a->name, '.'), *eb = strrchr(b->name, '.');
        r = name_compare(ea ? ea : "", eb ? eb : "");
    }
    if (r == 0) r = name_compare(a->name, b->name);
    return opt_r ? -r : r;
}

static int shell_safe(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    for (; *p; p++) {
        unsigned char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) continue;
        if (c && strchr("%+,-./:=@_", c)) continue;
        return 0;
    }
    return 1;
}

static void put_escape_char(char **out, size_t *w, size_t *cap, unsigned char c, int dollar)
{
    const char *e = NULL;
    if (*w + 8 >= *cap) { *cap = *cap * 2 + 32; *out = cu_xrealloc(*out, *cap); }
    if (c == '\a') e = "\\a";
    else if (c == '\b') e = "\\b";
    else if (c == '\t') e = "\\t";
    else if (c == '\n') e = "\\n";
    else if (c == '\v') e = "\\v";
    else if (c == '\f') e = "\\f";
    else if (c == '\r') e = "\\r";
    if (e) {
        while (*e) (*out)[(*w)++] = *e++;
    } else if (c < 0x20 || c == 0x7f) {
        if (dollar) { (*out)[(*w)++] = '\\'; (*out)[(*w)++] = '0' + ((c >> 6) & 7); (*out)[(*w)++] = '0' + ((c >> 3) & 7); (*out)[(*w)++] = '0' + (c & 7); }
        else { (*out)[(*w)++] = '\\'; (*out)[(*w)++] = '0' + ((c >> 6) & 7); (*out)[(*w)++] = '0' + ((c >> 3) & 7); (*out)[(*w)++] = '0' + (c & 7); }
    } else {
        (*out)[(*w)++] = (char)c;
    }
}

static char *quoted_name(const char *s)
{
    size_t n = strlen(s), w = 0, cap = n * 6 + 32, k;
    char *out;
    int style = quoting_style;
    int always = (style == 2 || style == 4 || style == 5 || style == 7);
    int escape = (style == 3 || style == 4);
    if (style == 0) return cu_xstrdup(s);
    out = cu_xmalloc(cap);
    if (style == 5) {
        out[w++] = '"';
        for (k = 0; k < n; k++) {
            unsigned char c = (unsigned char)s[k];
            if (c == '"' || c == '\\') { out[w++] = '\\'; out[w++] = (char)c; }
            else if (c < 0x20 || c == 0x7f) put_escape_char(&out, &w, &cap, c, 1);
            else out[w++] = (char)c;
        }
        out[w++] = '"'; out[w] = '\0';
        return out;
    }
    if (style == 6) {
        for (k = 0; k < n; k++) {
            unsigned char c = (unsigned char)s[k];
            if (c == ' ') { out[w++] = '\\'; out[w++] = ' '; }
            else if (c == '\\') { out[w++] = '\\'; out[w++] = '\\'; }
            else if (c < 0x20 || c == 0x7f) put_escape_char(&out, &w, &cap, c, 1);
            else out[w++] = (char)c;
        }
        out[w] = '\0';
        return out;
    }
    if (style == 7) {
        const char lq[] = "\xe2\x80\x98", rq[] = "\xe2\x80\x99";
        for (k = 0; k < 3; k++) out[w++] = lq[k];
        for (k = 0; k < n; k++) {
            unsigned char c = (unsigned char)s[k];
            if (c == '\\') { out[w++] = '\\'; out[w++] = '\\'; }
            else if (c < 0x20 || c == 0x7f) put_escape_char(&out, &w, &cap, c, 1);
            else out[w++] = (char)c;
        }
        for (k = 0; k < 3; k++) out[w++] = rq[k];
        out[w] = '\0';
        return out;
    }
    if (!always && shell_safe(s)) { free(out); return cu_xstrdup(s); }
    if (strchr(s, '\'')) {
        if (!strpbrk(s, "\"$`\\!\n")) {
            out[w++] = '"';
            for (k = 0; k < n; k++) out[w++] = s[k];
            out[w++] = '"'; out[w] = '\0';
            return out;
        }
    }
    out[w++] = '\'';
    for (k = 0; k < n; k++) {
        unsigned char c = (unsigned char)s[k];
        if (c == '\'') {
            out[w++] = '\''; out[w++] = '\\'; out[w++] = '\''; out[w++] = '\'';
        } else if (escape && (c < 0x20 || c == 0x7f)) {
            out[w++] = '\''; out[w++] = '$'; out[w++] = '\'';
            put_escape_char(&out, &w, &cap, c, 1);
            out[w++] = '\''; out[w++] = '\'';
        } else {
            out[w++] = (char)c;
        }
    }
    out[w++] = '\''; out[w] = '\0';
    return out;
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
        out = quoted_name(e->name);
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

static void format_human_size(unsigned long long v, char *buf, size_t bufsz)
{
    static const char units[] = "KMGTPEZY";
    double d;
    int u = 0;
    if (v < 1024) { snprintf(buf, bufsz, "%llu", v); return; }
    d = (double)v;
    while (d >= 1024.0 && u < 8) { d /= 1024.0; u++; }
    if (d < 10.0) snprintf(buf, bufsz, "%.1f%c", d, units[u - 1]);
    else snprintf(buf, bufsz, "%.0f%c", d, units[u - 1]);
}

static unsigned long long blocks_of(const struct stat *st)
{
    unsigned long long b = (unsigned long long)st->st_blocks;
    unsigned long long bs = ls_block_size ? ls_block_size : 1024;
    if (b == 0) return 0;
    return (b * 512ULL + bs - 1) / bs;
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
                char *owned = NULL;
                if (opt_n) { snprintf(tmp, sizeof tmp, "%lu", (unsigned long)e->st.st_uid); nm = tmp; }
                else { owned = cu_uid_name(e->st.st_uid); nm = owned; }
                d = (int)strlen(nm); if (d > width_owner) width_owner = d;
                free(owned);
            }
            if (show_group) {
                const char *nm;
                char tmp[32];
                char *owned = NULL;
                if (opt_n) { snprintf(tmp, sizeof tmp, "%lu", (unsigned long)e->st.st_gid); nm = tmp; }
                else { owned = cu_gid_name(e->st.st_gid); nm = owned; }
                d = (int)strlen(nm); if (d > width_group) width_group = d;
                free(owned);
            }
            if (S_ISCHR(e->st.st_mode) || S_ISBLK(e->st.st_mode)) {
                char tmp[64];
                snprintf(tmp, sizeof tmp, "%lu, %lu",
                         dev_major(e->st.st_rdev), dev_minor(e->st.st_rdev));
                d = (int)strlen(tmp);
            } else if (opt_human) {
                char tmp[32];
                format_human_size((unsigned long long)e->st.st_size, tmp, sizeof tmp);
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
        if (show_total && !opt_d) {
            unsigned long long bs = ls_block_size ? ls_block_size : 1024;
            unsigned long long tv = totale == 0 ? 0 : (totale * 512ULL + bs - 1) / bs;
            printf("total %llu\n", tv);
        }
    }

    if (lm) {
        for (k = 0; k < n; k++) {
            struct entry *e = &ents[k];
            char modebuf[12];
            char *dn;
            if (opt_i) printf("%*llu ", width_i, (unsigned long long)(e->ok ? e->st.st_ino : 0));
            if (opt_s) printf("%*llu ", width_s, e->ok ? blocks_of(&e->st) : 0ULL);
            dn = display_name(e);
            if (!e->ok) {
                printf("?--------- %*s %-*s %-*s %*s ???????????? ",
                       width_link, "?", width_owner, "?", width_group, "?", width_size, "?");
                print_colored_name(e, dn);
                putchar('\n');
                free(dn);
                continue;
            }
            cu_mode_string(e->st.st_mode, modebuf);
            {
                char ind = mode_indicator(e->path);
                if (ind) {
                    size_t ml = strlen(modebuf);
                    modebuf[ml] = ind;
                    modebuf[ml + 1] = '\0';
                }
            }
            printf("%s %*lu ", modebuf, width_link, (unsigned long)e->st.st_nlink);
            if (show_owner) {
                char tmp[32];
                char *owned = NULL;
                const char *nm;
                if (opt_n) { snprintf(tmp, sizeof tmp, "%lu", (unsigned long)e->st.st_uid); nm = tmp; }
                else { owned = cu_uid_name(e->st.st_uid); nm = owned; }
                printf("%-*s ", width_owner, nm);
                free(owned);
            }
            if (show_group) {
                char tmp[32];
                char *owned = NULL;
                const char *nm;
                if (opt_n) { snprintf(tmp, sizeof tmp, "%lu", (unsigned long)e->st.st_gid); nm = tmp; }
                else { owned = cu_gid_name(e->st.st_gid); nm = owned; }
                printf("%-*s ", width_group, nm);
                free(owned);
            }
            if (S_ISCHR(e->st.st_mode) || S_ISBLK(e->st.st_mode)) {
                char tmp[64];
                snprintf(tmp, sizeof tmp, "%lu, %lu",
                         dev_major(e->st.st_rdev), dev_minor(e->st.st_rdev));
                printf("%*s ", width_size, tmp);
            } else if (opt_human) {
                char tmp[32];
                format_human_size((unsigned long long)e->st.st_size, tmp, sizeof tmp);
                printf("%*s ", width_size, tmp);
            } else {
                printf("%*llu ", width_size, (unsigned long long)e->st.st_size);
            }
            {
                time_t t = entry_time(&e->st);
                time_t now = time(NULL);
                struct tm *tm = localtime(&t);
                char tbuf[160];
                if (tm) {
                    if (opt_time_style == 1) {
                        char base[96], zone[32];
                        long nsec = 0;
                        if (time_field == 1) { nsec = CU_ST_ATIM(&e->st).tv_nsec; }
                        else if (time_field == 2) { nsec = CU_ST_CTIM(&e->st).tv_nsec; }
                        else { nsec = CU_ST_MTIM(&e->st).tv_nsec; }
                        strftime(base, sizeof base, "%Y-%m-%d %H:%M:%S", tm);
                        strftime(zone, sizeof zone, "%z", tm);
                        snprintf(tbuf, sizeof tbuf, "%s.%09ld %s", base, nsec, zone);
                    } else if (opt_time_style == 2) strftime(tbuf, sizeof tbuf, "%Y-%m-%d %H:%M", tm);
                    else if (opt_time_style == 3) {
                        if (t > now + 3600 || now - t > 180L * 24 * 3600)
                            strftime(tbuf, sizeof tbuf, "%Y-%m-%d   ", tm);
                        else
                            strftime(tbuf, sizeof tbuf, "%m-%d %H:%M", tm);
                    } else if (opt_time_style == 4 && opt_time_style_fmt) {
                        strftime(tbuf, sizeof tbuf, opt_time_style_fmt, tm);
                    } else if (t > now + 3600 || now - t > 180L * 24 * 3600)
                        strftime(tbuf, sizeof tbuf, "%b %e  %Y", tm);
                    else
                        strftime(tbuf, sizeof tbuf, "%b %e %H:%M", tm);
                } else strcpy(tbuf, "?");
                fputs(tbuf, stdout);
                putchar(' ');
                print_colored_name(e, dn);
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
                    fputs(" -> ", stdout);
                    if (color_on) {
                        struct stat tst;
                        char *tp = NULL;
                        const char *code = color_for_target(e, target, &tst, &tp);
                        if (code && *code) {
                            color_begin(code);
                            fputs(target, stdout);
                            fputs("\033[0m", stdout);
                        } else fputs(target, stdout);
                        free(tp);
                    } else fputs(target, stdout);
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
            print_colored_name(&ents[k], dn);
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
        if (opt_width_set) width = opt_width_set;
        if (cols_env) {
            char *ep;
            long v;
            errno = 0;
            v = strtol(cols_env, &ep, 10);
            if (errno == 0 && ep != cols_env && *ep == '\0' &&
                v > 0 && v <= INT_MAX)
                width = (int)v;
        }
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
                print_colored_name(&ents[idx], names[idx]);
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
        print_colored_name(&ents[k], dn);
        putchar('\n');
        free(dn);
    }
}

static int stat_for(const char *path, struct stat *st, int follow)
{
    return follow ? stat(path, st) : lstat(path, st);
}

struct dirframe {
    char *path;
    char **subdirs;
    size_t nsub;
    size_t subidx;
    int have_anc;
};

/* List one directory: check cycles, print the header and entries, and collect
 * subdirectory paths for -R. Returns 0 and fills *fr on success, -1 on error. */
static int enter_dir(const char *path, int print_header, int *first_block,
                     struct dirframe *fr)
{
    DIR *d;
    struct dirent *de;
    struct entry *ents = NULL;
    size_t n = 0, cap = 0;
    char **subdirs = NULL;
    size_t nsub = 0, subcap = 0;
    struct stat dst;
    int have_anc = 0;
    size_t k;

    if (stat(path, &dst) == 0) {
        if (in_anc(dst.st_dev, dst.st_ino)) {
            cu_error(0, ELOOP, "cannot open directory '%s': cyclic symbolic link", path);
            status = 1;
            return -1;
        }
        if (nanc == capanc) {
            capanc = capanc ? capanc * 2 : 16;
            anc = cu_xrealloc(anc, capanc * sizeof *anc);
        }
        anc[nanc].dev = dst.st_dev;
        anc[nanc].ino = dst.st_ino;
        nanc++;
        have_anc = 1;
    }
    d = opendir(path);
    if (!d) {
        cu_error(0, errno, "cannot open directory '%s'", path);
        status = 1;
        if (have_anc && nanc > 0) nanc--;
        return -1;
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
        {
            int skip = 0, ii;
            size_t nl = strlen(de->d_name);
            if (opt_ignore_backups && nl > 0 && de->d_name[nl - 1] == '~') skip = 1;
            for (ii = 0; !skip && ii < nignore_patterns; ii++)
                if (fnmatch(ignore_patterns[ii], de->d_name, 0) == 0) skip = 1;
            if (skip) continue;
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
    fr->path = cu_xstrdup(path);
    fr->subdirs = subdirs;
    fr->nsub = nsub;
    fr->subidx = 0;
    fr->have_anc = have_anc;
    return 0;
}

/* Iterative depth-first -R walk using an explicit directory stack. */
static void list_dir(const char *root, int print_header, int *first_block)
{
    struct dirframe *stack = NULL;
    size_t nstack = 0, cap = 0;
    struct dirframe first;

    if (enter_dir(root, print_header, first_block, &first) != 0) return;
    cap = 8;
    stack = cu_xmalloc(cap * sizeof *stack);
    stack[nstack++] = first;

    while (nstack > 0) {
        size_t top = nstack - 1;
        struct dirframe *f = &stack[top];
        if (f->subidx < f->nsub) {
            char *sub = f->subdirs[f->subidx];
            struct dirframe nf;
            f->subdirs[f->subidx] = NULL;
            f->subidx++;
            if (enter_dir(sub, 1, first_block, &nf) == 0) {
                if (nstack == cap) {
                    cap *= 2;
                    stack = cu_xrealloc(stack, cap * sizeof *stack);
                }
                stack[nstack++] = nf;
            }
            free(sub);
            continue;
        }
        {
            struct dirframe done = stack[top];
            size_t k;
            nstack--;
            for (k = 0; k < done.nsub; k++) free(done.subdirs[k]);
            free(done.subdirs);
            free(done.path);
            if (done.have_anc && nanc > 0) nanc--;
        }
    }
    free(stack);
}

int cu_ls_main(int argc, char **argv)
{
    int opt, i;
    int first_block = 1;
    int longf;

    cu_init(argv[0]);
    if (strcmp(cu_prog, "dir") == 0) format_mode = 'C';
    else if (strcmp(cu_prog, "vdir") == 0) opt_l = 1;
    setlocale(LC_ALL, "");
    int color_when = 0; /* 0 never, 1 always, 2 auto */
    while ((opt = getopt(argc, argv, "aA1lCxdRrSsFipHknLgotucfmqK::bhBI:J:NQY:T:M:E:W:ZD")) != -1) {
        switch (opt) {
        case 'b': quoting_style = 6; break;
        case 'h': opt_human = 1; break;
        case 'I':
            if (nignore_patterns < 32) ignore_patterns[nignore_patterns++] = cu_xstrdup(optarg);
            break;
        case 'B': opt_ignore_backups = 1; break;
        case 'J':
            if (strcmp(optarg, "none") == 0) { opt_F = 0; opt_p = 0; }
            else if (strcmp(optarg, "slash") == 0 || strcmp(optarg, "file-type") == 0) { opt_p = 1; opt_F = 0; }
            else if (strcmp(optarg, "classify") == 0) { opt_F = 1; opt_p = 0; }
            else { cu_error(0, 0, "invalid argument '%s' for '--indicator-style'", optarg); return 2; }
            break;
        case 'N': quoting_style = 0; break;
        case 'Q': quoting_style = 5; break;
        case 'Y':
            if (strcmp(optarg, "none") == 0) opt_f = 1;
            else if (strcmp(optarg, "time") == 0) opt_t = 1;
            else if (strcmp(optarg, "size") == 0) opt_S = 1;
            else if (strcmp(optarg, "extension") == 0) opt_ext = 1;
            else if (strcmp(optarg, "version") == 0) opt_ver = 1;
            else if (strcmp(optarg, "width") == 0) { }
            else { cu_error(0, 0, "invalid argument '%s' for '--sort'", optarg); return 2; }
            break;
        case 'T': { long long v; if (cu_parse_ll(optarg, &v) != 0 || v <= 0) return 2; break; }
        case 'M':
            if (strcmp(optarg, "atime") == 0 || strcmp(optarg, "access") == 0 || strcmp(optarg, "use") == 0) time_field = 1;
            else if (strcmp(optarg, "ctime") == 0 || strcmp(optarg, "status") == 0) time_field = 2;
            else if (strcmp(optarg, "mtime") == 0 || strcmp(optarg, "modification") == 0) time_field = 0;
            else { cu_error(0, 0, "invalid argument '%s' for '--time'", optarg); return 2; }
            break;
        case 'E':
            if (strcmp(optarg, "full-iso") == 0) opt_time_style = 1;
            else if (strcmp(optarg, "long-iso") == 0) opt_time_style = 2;
            else if (strcmp(optarg, "iso") == 0) opt_time_style = 3;
            else if (strcmp(optarg, "locale") == 0) opt_time_style = 0;
            else if (optarg[0] == '+') { opt_time_style = 4; opt_time_style_fmt = optarg + 1; }
            else { cu_error(0, 0, "invalid argument '%s' for '--time-style'", optarg); return 2; }
            break;
        case 'W': { long long v; if (cu_parse_ll(optarg, &v) != 0 || v <= 0) return 2; opt_width_set = (int)v; break; }
        case 'Z': break;
        case 'D': break;
        case 'a': opt_a = 1; break;
        case 'A': opt_A = 1; break;
        case '1': format_mode = '1'; opt_l = opt_n = opt_g = opt_o = 0; break;
        case 'l': opt_l = 1; format_mode = 0; break;
        case 'C': format_mode = 'C'; opt_l = opt_n = opt_g = opt_o = 0; break;
        case 'x': format_mode = 'x'; opt_l = opt_n = opt_g = opt_o = 0; break;
        case 'm': format_mode = 'm'; opt_l = opt_n = opt_g = opt_o = 0; break;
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
        case 'n': opt_n = 1; format_mode = 0; break;
        case 'g': opt_g = 1; format_mode = 0; break;
        case 'o': opt_o = 1; format_mode = 0; break;
        case 'q': opt_q = 1; break;
        case 'f': opt_f = 1; opt_a = 1; break;
        case 'u': time_field = 1; break;
        case 'c': time_field = 2; break;
        case 'K':
            if (!optarg || strcmp(optarg, "always") == 0 || strcmp(optarg, "yes") == 0 ||
                strcmp(optarg, "force") == 0) color_when = 1;
            else if (strcmp(optarg, "auto") == 0 || strcmp(optarg, "tty") == 0 ||
                     strcmp(optarg, "if-tty") == 0) color_when = 2;
            else if (strcmp(optarg, "never") == 0 || strcmp(optarg, "no") == 0 ||
                     strcmp(optarg, "none") == 0) color_when = 0;
            else {
                cu_error(0, 0, "invalid argument '%s' for '--color'", optarg);
                return 2;
            }
            break;
        default: return 2;
        }
    }
    if (opt_k) ls_block_size = 1024;
    else {
        unsigned long long envbs = cu_block_size_env("LS_BLOCK_SIZE");
        if (envbs) ls_block_size = envbs;
        else if (getenv("POSIXLY_CORRECT") != NULL) ls_block_size = 512;
                    else {
#if defined(CU_PROFILE_BSD) || defined(CU_PROFILE_POSIX)
            ls_block_size = 512;
#else
            ls_block_size = 1024;
#endif
            }
    }
    {
#if defined(CU_PROFILE_POSIX)
        const char *qs = NULL;
#else
        const char *qs = getenv("QUOTING_STYLE");
#endif
        if (qs) {
            if (strcmp(qs, "literal") == 0) quoting_style = 0;
            else if (strcmp(qs, "shell") == 0) quoting_style = 1;
            else if (strcmp(qs, "shell-always") == 0) quoting_style = 2;
            else if (strcmp(qs, "shell-escape") == 0) quoting_style = 3;
            else if (strcmp(qs, "shell-escape-always") == 0) quoting_style = 4;
            else if (strcmp(qs, "c") == 0) quoting_style = 5;
            else if (strcmp(qs, "escape") == 0) quoting_style = 6;
            else if (strcmp(qs, "locale") == 0 || strcmp(qs, "clocale") == 0) quoting_style = 7;
        }
    }
    longf = long_mode();
    if (color_when == 1) color_on = 1;
    else if (color_when == 2) {
        const char *term = getenv("TERM");
        color_on = isatty(STDOUT_FILENO) && term && strcmp(term, "dumb") != 0;
    }
    if (color_on) init_colors();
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
