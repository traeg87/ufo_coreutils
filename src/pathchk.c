#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <string.h>
#include <unistd.h>

static int portable_char(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
}

static int check_portable(const char *path)
{
    size_t comp = 0, i;
    if (!*path) {
        cu_error(0, 0, "empty pathname");
        return -1;
    }
    if (strlen(path) >= 256) {
        cu_error(0, 0, "pathname too long: '%s'", path);
        return -1;
    }
    for (i = 0; path[i]; i++) {
        unsigned char c = (unsigned char)path[i];
        if (c == '/') {
            if (comp == 0) {
                cu_error(0, 0, "empty component in '%s'", path);
                return -1;
            }
            comp = 0;
        } else {
            if (!portable_char(c)) {
                cu_error(0, 0, "non-portable character in '%s'", path);
                return -1;
            }
            comp++;
            if (comp > 14) {
                cu_error(0, 0, "component too long in '%s'", path);
                return -1;
            }
        }
    }
    if (comp == 0 && i > 1) {
        cu_error(0, 0, "trailing slash in '%s'", path);
        return -1;
    }
    return 0;
}

static int check_native(const char *path)
{
    long name_max, path_max;
    size_t comp = 0, i;
    if (!*path) {
        cu_error(0, 0, "empty pathname");
        return -1;
    }
    name_max = pathconf("/", _PC_NAME_MAX);
    if (name_max < 0) name_max = NAME_MAX;
    path_max = pathconf("/", _PC_PATH_MAX);
    if (path_max > 0 && strlen(path) >= (size_t)path_max) {
        cu_error(0, 0, "pathname too long: '%s'", path);
        return -1;
    }
    for (i = 0; path[i]; i++) {
        if (path[i] == '/') {
            comp = 0;
        } else if (++comp > (size_t)name_max) {
            cu_error(0, 0, "component too long in '%s'", path);
            return -1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt, portable = 0, status = 0, i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "p")) != -1) {
        switch (opt) {
        case 'p': portable = 1; break;
        default: return 2;
        }
    }
    if (optind == argc) {
        cu_error(2, 0, "usage: pathchk [-p] pathname...");
        return 2;
    }
    for (i = optind; i < argc; i++) {
        int r = portable ? check_portable(argv[i]) : check_native(argv[i]);
        if (r != 0) status = 1;
    }
    return status;
}
