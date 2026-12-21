#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

static int kflag, portable, traditional, status;
static unsigned long long unit = 512;

struct mnt {
    char *src;
    char *dir;
    dev_t dev;
};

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
    return (unsigned long long)(bytes / (long double)unit);
}

static void print_fs(const char *name, const char *mount)
{
    struct statvfs vfs;
    unsigned long long fr, total, used, avail, free_inodes;
    long double pct;
    char capbuf[32];

    if (statvfs(mount, &vfs) != 0) {
        cu_error(0, errno, "%s", mount);
        status = 1;
        return;
    }
    fr = vfs.f_frsize ? (unsigned long long)vfs.f_frsize : (unsigned long long)vfs.f_bsize;
    total = scale_blocks((unsigned long long)vfs.f_blocks, fr);
    used = scale_blocks((unsigned long long)(vfs.f_blocks - vfs.f_bfree), fr);
    avail = scale_blocks((unsigned long long)vfs.f_bavail, fr);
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
    if (portable) {
        /* POSIX -P format: one line per file system. */
        printf("%s %llu %llu %llu %s %s\n", name, total, used, avail, capbuf, mount);
    } else if (traditional) {
        printf("%s %llu %llu %llu %llu %s %llu %s\n",
               name, total, used, avail, total, capbuf, free_inodes, mount);
    } else {
        printf("%s %llu %llu %s %llu %s\n",
               name, used, avail, capbuf, free_inodes, mount);
    }
}

static void print_header(void)
{
    const char *label = kflag ? "1024-blocks" : "512-blocks";
    if (portable)
        printf("Filesystem %s Used Available Capacity Mounted on\n", label);
    else if (traditional)
        printf("Filesystem %s Used Available Total Capacity Free-inodes Mounted on\n", label);
    else
        printf("Filesystem %s Used Available Capacity Free-inodes Mounted on\n", label);
}

int main(int argc, char **argv)
{
    int opt, i;
    struct mnt *mnts;
    size_t nmnts = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "kPt")) != -1) {
        switch (opt) {
        case 'k': kflag = 1; break;
        case 'P': portable = 1; break;
        case 't': traditional = 1; break;
        default: return 2;
        }
    }
    unit = kflag ? 1024ULL : 512ULL;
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
            for (b = 0; b < a; b++)
                if (mnts[b].dev == mnts[a].dev) { dup = 1; break; }
            if (dup) continue;
            {
                struct statvfs vfs;
                if (statvfs(mnts[a].dir, &vfs) != 0) continue;
                if (vfs.f_blocks == 0) continue;
            }
            print_fs(mnts[a].src, mnts[a].dir);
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
                        print_fs(mnts[a].src, mnts[a].dir);
                        found = 1;
                        break;
                    }
                }
                if (!found) print_fs(argv[i], argv[i]);
            }
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); status = 1; }
    if (mnts) {
        size_t a;
        for (a = 0; a < nmnts; a++) { free(mnts[a].src); free(mnts[a].dir); }
        free(mnts);
    }
    return status;
}
