#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/sysmacros.h>
#else
#define makedev(mi, ma) ((dev_t)(((mi) << 8) | (ma)))
#endif

static int parse_dev(const char *s, unsigned long *out)
{
    char *end;
    unsigned long v;
    if (!*s) return -1;
    errno = 0;
    v = strtoul(s, &end, 0);
    if (errno || *end) return -1;
    *out = v;
    return 0;
}

int main(int argc, char **argv)
{
    int opt, i, status = 0;
    const char *modestr = NULL;
    mode_t mode = 0666;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "m:")) != -1) {
        switch (opt) {
        case 'm': modestr = optarg; break;
        default: return 2;
        }
    }
    if (argc - optind < 2) {
        cu_error(2, 0, "usage: mknod [-m mode] name type [major minor]");
        return 2;
    }
    i = optind;
    if (modestr) {
        if (cu_parse_mode(modestr, 0, umask(0), &mode) != 0) {
            cu_error(2, 0, "invalid mode '%s'", modestr);
            return 2;
        }
    } else {
        mode_t u = umask(0);
        umask(u);
        mode = 0666 & ~u;
    }
    while (i < argc) {
        const char *name = argv[i++];
        const char *type;
        mode_t m = mode;
        dev_t dev = 0;
        if (i >= argc) { cu_error(2, 0, "missing file type"); return 2; }
        type = argv[i++];
        if (strcmp(type, "p") == 0 || strcmp(type, "fifo") == 0) {
            m |= S_IFIFO;
            if (mkfifo(name, mode & 07777) != 0) {
                cu_error(0, errno, "cannot create fifo '%s'", name);
                status = 1;
            } else if (modestr && chmod(name, mode & 07777) != 0) {
                cu_error(0, errno, "cannot change permissions of '%s'", name);
                status = 1;
            }
            continue;
        }
        if (strcmp(type, "b") == 0) m |= S_IFBLK;
        else if (strcmp(type, "c") == 0 || strcmp(type, "u") == 0) m |= S_IFCHR;
        else {
            cu_error(2, 0, "invalid file type '%s'", type);
            return 2;
        }
        if (i + 1 >= argc) { cu_error(2, 0, "missing major or minor number"); return 2; }
        {
            unsigned long maj, min;
            if (parse_dev(argv[i], &maj) != 0 || parse_dev(argv[i + 1], &min) != 0) {
                cu_error(2, 0, "invalid device number");
                return 2;
            }
            dev = makedev((unsigned)maj, (unsigned)min);
            i += 2;
        }
        if (mknod(name, m, dev) != 0) {
            cu_error(0, errno, "cannot create special file '%s'", name);
            status = 1;
        } else if (modestr && chmod(name, mode & 07777) != 0) {
            cu_error(0, errno, "cannot change permissions of '%s'", name);
            status = 1;
        }
    }
    return status;
}
