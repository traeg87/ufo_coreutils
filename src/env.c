#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;
static char *empty_env[] = { NULL };

int main(int argc, char **argv)
{
    int i = 1, clear = 0;
    static char *empty_env2[] = { NULL };

    cu_init(argv[0]);
    while (i < argc) {
        if (strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "-") == 0) {
            clear = 1;
            i++;
        } else if (strcmp(argv[i], "--") == 0) {
            i++;
            break;
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            cu_error(0, 0, "invalid option '%s'", argv[i]);
            return 125;
        } else {
            break;
        }
    }
    if (clear) environ = empty_env;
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
