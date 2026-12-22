#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int verbose_flag;

static int make_one(const char *path, int parents, int have_mode, mode_t mode)
{
    if (!parents) {
        if (mkdir(path, 0777) != 0) {
            cu_error(0, errno, "cannot create directory '%s'", path);
            return -1;
        }
        if (have_mode && chmod(path, mode) != 0) {
            cu_error(0, errno, "cannot set mode of '%s'", path);
            return -1;
        }
        if (verbose_flag) printf("mkdir: created directory '%s'\n", path);
        return 0;
    }
    {
        size_t len = strlen(path);
        char *p = cu_xstrdup(path);
        size_t i;
        int rc = 0;

        /* Drop trailing slashes (but keep "/" itself). */
        while (len > 1 && p[len - 1] == '/') p[--len] = '\0';
        for (i = 1; i <= len; i++) {
            if (p[i] == '/' || p[i] == '\0') {
                char saved = p[i];
                int last = (p[i] == '\0');
                struct stat st;
                p[i] = '\0';
                if (p[0] != '\0') {
                    if (mkdir(p, 0777) != 0) {
                        if (errno == EEXIST) {
                            if (stat(p, &st) != 0 || !S_ISDIR(st.st_mode)) {
                                cu_error(0, EEXIST, "cannot create directory '%s'", path);
                                rc = -1;
                                break;
                            }
                        } else {
                            cu_error(0, errno, "cannot create directory '%s'", path);
                            rc = -1;
                            break;
                        }
                    } else {
                        if (verbose_flag) printf("mkdir: created directory '%s'\n", p);
                        if (last && have_mode) {
                            if (chmod(p, mode) != 0) {
                                cu_error(0, errno, "cannot set mode of '%s'", path);
                                rc = -1;
                                break;
                            }
                        }
                    }
                }
                p[i] = saved;
            }
        }
        free(p);
        return rc;
    }
}

int main(int argc, char **argv)
{
    int opt, parents = 0, have_mode = 0, status = 0;
    mode_t mode = 0;
    int i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "m:pvZ::")) != -1) {
        switch (opt) {
        case 'Z': (void)optarg; break;
        case 'v': verbose_flag = 1; break;
        case 'm':
            if (cu_parse_mode(optarg, 0777, 0, &mode) != 0) {
                cu_error(2, 0, "invalid mode '%s'", optarg);
                return 2;
            }
            have_mode = 1;
            break;
        case 'p': parents = 1; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        cu_error(2, 0, "usage: mkdir [-p] [-m mode] directory...");
        return 2;
    }
    for (i = optind; i < argc; i++)
        if (make_one(argv[i], parents, have_mode, mode) != 0) status = 1;
    return status;
}
