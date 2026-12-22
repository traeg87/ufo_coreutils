#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

static int kflag, portable, traditional, status;
static int all_flag, human_flag, si_flag, inodes_flag, local_flag, print_type_flag;
static unsigned long long unit = 1024;
static unsigned long long explicit_bs;
static const char *type_filter, *exclude_type;

struct mnt {
    char *src;
    char *dir;
    char *fstype;
    dev_t dev;
};

static unsigned long long parse_size_df(const char *s, int *ok)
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

static void unescape_field(char *s)
{
    char *r = s, *w = s;
    while (*r) {
        if (r[0] == '\\' && r[1] >= '0' && r[1] <= '7' &&
            r[2] >= '0' && r[2] <= '7' && r[3] >= '0' && r[3] <= '7') {
            int v = (r[1] - '0') * 64 + (r[2] - '0') * 8 + (r[3] - '0');
            *w++ = (char)v;
            r += 4;
        } else {
            *w++ = *r++;
        }
    }
    *w = '\0';
}

static struct mnt *read_mounts(size_t *count)
{
    static const char *paths[] = { "/etc/mtab", "/proc/self/mounts", NULL };
    FILE *fp = NULL;
    int i;
    struct mnt *arr = NULL;
    size_t n = 0, cap = 0;
    char *line = NULL;
    size_t linecap = 0;

    for (i = 0; paths[i]; i++) {
        fp = fopen(paths[i], "r");
        if (fp) break;
    }
    if (!fp) return NULL;
    while (getline(&line, &linecap, fp) >= 0) {
        char *fields[4];
        char *p = line;
        int f;
        struct stat st;
        for (f = 0; f < 4; f++) {
            fields[f] = NULL;
            while (*p == ' ' || *p == '\t') p++;
            if (!*p) break;
            fields[f] = p;
            while (*p && *p != ' ' && *p != '\t' && *p != '\n') p++;
            if (*p) *p++ = '\0';
        }
        if (f < 2) continue;
        unescape_field(fields[0]);
        unescape_field(fields[1]);
        if (stat(fields[1], &st) != 0) continue;
        if (n == cap) {
            cap = cap ? cap * 2 : 64;
            arr = cu_xrealloc(arr, cap * sizeof *arr);
        }
        arr[n].src = cu_xstrdup(fields[0]);
        arr[n].dir = cu_xstrdup(fields[1]);
        arr[n].fstype = cu_xstrdup(f >= 3 && fields[2] ? fields[2] : "-");
        arr[n].dev = st.st_dev;
        n++;
    }
    free(line);
    fclose(fp);
    *count = n;
    return arr;
}

static unsigned long long scale_blocks(unsigned long long blocks, unsigned long long fr)
{
    long double bytes = (long double)blocks * (long double)fr;
    if (human_flag || si_flag) return (unsigned long long)bytes;
    return (unsigned long long)(bytes / (long double)unit);
}

static void format_human(unsigned long long bytes, char *buf, size_t bufsz)
{
    static const char units[] = "KMGTPEZY";
    double base = si_flag ? 1000.0 : 1024.0;
    double d;
    int u = 0;
    if (bytes < (unsigned long long)base) { snprintf(buf, bufsz, "%llu", bytes); return; }
    d = (double)bytes;
    while (d >= base && u < 8) { d /= base; u++; }
    if (d < 10.0) snprintf(buf, bufsz, "%.1f%c", d, units[u - 1]);
    else snprintf(buf, bufsz, "%.0f%c", d, units[u - 1]);
}

static int fs_filtered(const char *fstype)
{
    if (type_filter) {
        const char *p = type_filter;
        int match = 0;
        while (*p) {
            const char *comma = strchr(p, ',');
            size_t len = comma ? (size_t)(comma - p) : strlen(p);
            if (strlen(fstype) == len && strncmp(fstype, p, len) == 0) match = 1;
            if (!comma) break;
            p = comma + 1;
        }
        if (!match) return 1;
    }
    if (exclude_type) {
        const char *p = exclude_type;
        while (*p) {
            const char *comma = strchr(p, ',');
            size_t len = comma ? (size_t)(comma - p) : strlen(p);
            if (strlen(fstype) == len && strncmp(fstype, p, len) == 0) return 1;
            if (!comma) break;
            p = comma + 1;
        }
    }
    if (local_flag) {
        static const char *remote[] = { "nfs", "nfs4", "cifs", "smb3", "smbfs", "sshfs", "fuse.sshfs", "afs", "coda", "9p", "ncpfs", NULL };
        int i;
        for (i = 0; remote[i]; i++)
            if (strcmp(fstype, remote[i]) == 0) return 1;
    }
    return 0;
}

static void print_fs(const char *name, const char *mount, const char *fstype)
{
    struct statvfs vfs;
    unsigned long long fr, total, used, avail, free_inodes;
    long double pct;
    char capbuf[32], tbuf[32], ubuf[32], abuf[32];

    if (statvfs(mount, &vfs) != 0) {
        cu_error(0, errno, "%s", mount);
        status = 1;
        return;
    }
    fr = vfs.f_frsize ? (unsigned long long)vfs.f_frsize : (unsigned long long)vfs.f_bsize;
    if (inodes_flag) {
        total = (unsigned long long)vfs.f_files;
        used = total >= (unsigned long long)vfs.f_ffree ? total - (unsigned long long)vfs.f_ffree : 0;
        avail = (unsigned long long)vfs.f_ffree;
        snprintf(tbuf, sizeof tbuf, "%llu", total);
        snprintf(ubuf, sizeof ubuf, "%llu", used);
        snprintf(abuf, sizeof abuf, "%llu", avail);
    } else {
        total = scale_blocks((unsigned long long)vfs.f_blocks, fr);
        used = scale_blocks((unsigned long long)(vfs.f_blocks - vfs.f_bfree), fr);
        avail = scale_blocks((unsigned long long)vfs.f_bavail, fr);
        if (human_flag || si_flag) {
            format_human((unsigned long long)vfs.f_blocks * fr, tbuf, sizeof tbuf);
            format_human((unsigned long long)(vfs.f_blocks - vfs.f_bfree) * fr, ubuf, sizeof ubuf);
            format_human((unsigned long long)vfs.f_bavail * fr, abuf, sizeof abuf);
        } else {
            snprintf(tbuf, sizeof tbuf, "%llu", total);
            snprintf(ubuf, sizeof ubuf, "%llu", used);
            snprintf(abuf, sizeof abuf, "%llu", avail);
        }
    }
    free_inodes = (unsigned long long)vfs.f_ffree;
    if (used + avail == 0) {
        snprintf(capbuf, sizeof capbuf, "-");
    } else {
        pct = ((long double)used * 100.0L) / (long double)(used + avail);
        {
            unsigned long long p = (unsigned long long)pct;
            if ((long double)p < pct) p++;
            snprintf(capbuf, sizeof capbuf, "%llu%%", p);
        }
    }
    if (inodes_flag) {
        printf("%s%s%s %s %s %s %s %s\n", name,
               print_type_flag ? " " : "", print_type_flag ? fstype : "",
               tbuf, ubuf, abuf, capbuf, mount);
    } else if (portable) {
        printf("%s%s%s %s %s %s %s %s\n", name,
               print_type_flag ? " " : "", print_type_flag ? fstype : "",
               tbuf, ubuf, abuf, capbuf, mount);
    } else if (traditional) {
        printf("%s %llu %llu %llu %llu %s %llu %s\n",
               name, total, used, avail, total, capbuf, free_inodes, mount);
    } else if (print_type_flag) {
        printf("%s %s %s %s %s %llu %s\n", name, fstype, ubuf, abuf, capbuf, free_inodes, mount);
    } else {
        printf("%s %s %s %s %llu %s\n",
               name, ubuf, abuf, capbuf, free_inodes, mount);
    }
}

static void print_header(void)
{
    const char *label;
    static char bs_label[64];
    if (human_flag || si_flag) label = "Size";
    else if (explicit_bs) {
        if (explicit_bs % (1024ULL * 1024 * 1024) == 0)
            snprintf(bs_label, sizeof bs_label, "%lluG-blocks", explicit_bs / (1024ULL * 1024 * 1024));
        else if (explicit_bs % (1024ULL * 1024) == 0)
            snprintf(bs_label, sizeof bs_label, "%lluM-blocks", explicit_bs / (1024ULL * 1024));
        else if (explicit_bs % 1024 == 0)
            snprintf(bs_label, sizeof bs_label, "%lluK-blocks", explicit_bs / 1024);
        else snprintf(bs_label, sizeof bs_label, "%llu-blocks", explicit_bs);
        label = bs_label;
    } else label = kflag ? "1024-blocks" : "512-blocks";
    if (inodes_flag) {
        printf("Filesystem %sInodes IUsed IFree IUse%% Mounted on\n",
               print_type_flag ? "Type " : "");
    } else if (portable) {
        printf("Filesystem %s%s Used Available Capacity Mounted on\n",
               print_type_flag ? "Type " : "", label);
    } else if (traditional) {
        printf("Filesystem %s Used Available Total Capacity Free-inodes Mounted on\n", label);
    } else {
        printf("Filesystem %s%s Used Available Capacity Free-inodes Mounted on\n",
               print_type_flag ? "Type " : "", label);
    }
}

int main(int argc, char **argv)
{
    int opt, i;
    struct mnt *mnts;
    size_t nmnts = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "aB:hHiIklt:Tx:P")) != -1) {
        switch (opt) {
        case 'a': all_flag = 1; break;
        case 'B': {
            int ok;
            unsigned long long v = parse_size_df(optarg, &ok);
            if (!ok || v == 0) { cu_error(2, 0, "invalid block size '%s'", optarg); return 2; }
            explicit_bs = v;
            unit = v;
            break;
        }
        case 'h': human_flag = 1; break;
        case 'H': si_flag = 1; break;
        case 'i': inodes_flag = 1; break;
        case 'I': break;
        case 'l': local_flag = 1; break;
        case 'k': kflag = 1; break;
        case 'P': portable = 1; break;
        case 'T': print_type_flag = 1; break;
        case 't':
            if (!optarg || strcmp(optarg, ".") == 0 || strchr(optarg, '/') != NULL)
                traditional = 1;
            else type_filter = optarg;
            break;
        case 'x': exclude_type = optarg; break;
        default: return 2;
        }
    }
    if (kflag && !explicit_bs) unit = 1024ULL;
    else if (!explicit_bs && !human_flag && !si_flag) {
        unsigned long long envbs = cu_block_size_env("DF_BLOCK_SIZE");
        if (envbs) unit = envbs;
        else {
#if defined(CU_PROFILE_BSD) || defined(CU_PROFILE_POSIX)
            unit = 512ULL;
#else
            unit = 1024ULL;
#endif
        }
    }
    mnts = read_mounts(&nmnts);
    if (argc - optind == 0) {
        size_t a, b;
        if (!mnts) {
            cu_error(1, 0, "cannot read mount table");
            return 1;
        }
        print_header();
        for (a = 0; a < nmnts; a++) {
            int dup = 0;
            if (fs_filtered(mnts[a].fstype)) continue;
            if (!all_flag) {
                for (b = 0; b < a; b++)
                    if (mnts[b].dev == mnts[a].dev) { dup = 1; break; }
            }
            if (dup) continue;
            if (!all_flag) {
                struct statvfs vfs;
                if (statvfs(mnts[a].dir, &vfs) != 0) continue;
                if (vfs.f_blocks == 0) continue;
            }
            print_fs(mnts[a].src, mnts[a].dir, mnts[a].fstype);
        }
    } else {
        print_header();
        for (i = optind; i < argc; i++) {
            struct stat st;
            if (stat(argv[i], &st) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
            {
                size_t a;
                int found = 0;
                for (a = 0; a < nmnts; a++) {
                    if (mnts[a].dev == st.st_dev) {
                        if (!fs_filtered(mnts[a].fstype))
                            print_fs(mnts[a].src, mnts[a].dir, mnts[a].fstype);
                        found = 1;
                        break;
                    }
                }
                if (!found) print_fs(argv[i], argv[i], "-");
            }
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    if (mnts) {
        size_t a;
        for (a = 0; a < nmnts; a++) { free(mnts[a].src); free(mnts[a].dir); free(mnts[a].fstype); }
        free(mnts);
    }
    return status;
}
