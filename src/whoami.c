#include "cu.h"

#include <pwd.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    struct passwd *pw;
    int opt;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "")) != -1) return 2;
    if (optind != argc) {
        cu_error(2, 0, "extra operand '%s'", argv[optind]);
        return 2;
    }
    pw = getpwuid(geteuid());
    if (!pw || !pw->pw_name) {
        cu_error(1, 0, "cannot find name for user ID %lu", (unsigned long)geteuid());
        return 1;
    }
    puts(pw->pw_name);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, 0, "write error");
        return 1;
    }
    return 0;
}
