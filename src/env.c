#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;
static char *empty_env[] = { NULL };

int main(int argc, char **argv)
{
    int opt, i, clear = 0;
    static char *empty_env2[] = { NULL };

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "i")) != -1) {
        switch (opt) {
        case 'i': clear = 1; break;
        default: return 125;
        }
    }
    if (clear) environ = empty_env;
    i = optind;
    while (i < argc) {
        char *eq = strchr(argv[i], '=');
        if (!eq) break;
        if (eq == argv[i]) {
            cu_error(0, 0, "invalid environment variable name: '%s'", argv[i]);
            return 125;
        }
        {
            char *name = cu_xstrndup(argv[i], (size_t)(eq - argv[i]));
            if (setenv(name, eq + 1, 1) != 0) {
                int e = errno;
                cu_error(0, 0, "cannot set '%s': %s", name, strerror(e));
                free(name);
                return 125;
            }
            free(name);
        }
        i++;
    }
    if (i == argc) {
        char **p;
        for (p = environ; p && *p; p++) {
            puts(*p);
        }
        if ((fflush(stdout) != 0 || ferror(stdout))) {
            cu_error(0, errno, "write error");
            return 125;
        }
        return 0;
    }
    (void)empty_env2;
    execvp(argv[i], &argv[i]);
    {
        int e = errno;
        cu_error(0, e, "%s", argv[i]);
        return e == ENOENT ? 127 : 126;
    }
}
