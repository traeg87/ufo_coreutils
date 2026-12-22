#include "cu.h"

#include <errno.h>
#include <sys/utsname.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    struct utsname u;
    int opt;
    int m = 0, n = 0, r = 0, s = 0, v = 0, p = 0, i_hw = 0, o = 0;
    int first = 1;
    const char *vals[8];
    int i;
#if defined(__linux__)
    const char *os_name = "GNU/Linux";
#elif defined(__FreeBSD__)
    const char *os_name = "FreeBSD";
#elif defined(__APPLE__)
    const char *os_name = "Darwin";
#else
    const char *os_name = "unknown";
#endif
#if defined(__linux__)
    const char *proc_name = "unknown";
#else
    const char *proc_name = NULL;
#endif

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "amnpirsvo")) != -1) {
        switch (opt) {
        case 'a': m = n = r = s = v = o = 1; break;
        case 'm': m = 1; break;
        case 'n': n = 1; break;
        case 'r': r = 1; break;
        case 's': s = 1; break;
        case 'v': v = 1; break;
        case 'p': p = 1; break;
        case 'i': i_hw = 1; break;
        case 'o': o = 1; break;
        default: return 2;
        }
    }
    if (optind != argc) {
        cu_error(2, 0, "usage: uname [-amnrsvpiPo]");
        return 2;
    }
    if (!(m || n || r || s || v || p || i_hw || o)) s = 1;
    if (uname(&u) != 0) {
        cu_error(1, errno, "uname");
        return 1;
    }
    vals[0] = u.sysname; vals[1] = u.nodename; vals[2] = u.release;
    vals[3] = u.version; vals[4] = u.machine;
    vals[5] = proc_name ? proc_name : u.machine;
    vals[6] = proc_name ? proc_name : u.machine;
    vals[7] = os_name;
    {
        int sel[8] = { s, n, r, v, m, p, i_hw, o };
        for (i = 0; i < 8; i++) {
            if (!sel[i]) continue;
            if (!first) putchar(' ');
            fputs(vals[i], stdout);
            first = 0;
        }
        putchar('\n');
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        return 1;
    }
    return 0;
}
