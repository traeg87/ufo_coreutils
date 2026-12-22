#include "cu.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    struct utsname u;
    int opt;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "")) != -1) return 1;
    if (optind < argc) {
        cu_error(0, 0, "extra operand '%s'", argv[optind]);
        return 1;
    }
    if (uname(&u) != 0) {
        cu_error(1, errno, "uname");
    }
    puts(u.machine);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        return 1;
    }
    return 0;
}
