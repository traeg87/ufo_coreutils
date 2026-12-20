#include "cu.h"

#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char *name;
    struct passwd *pw;
    int i = 1;

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) i = 2;
    if (argc != i) {
        cu_error(2, 0, "usage: logname");
        return 2;
    }
    name = getlogin();
    if (!name) {
        pw = getpwuid(getuid());
        if (pw) name = pw->pw_name;
    }
    if (!name) {
        cu_error(0, 0, "no login name");
        return 1;
    }
    puts(name);
    return (fflush(stdout) == 0 && !ferror(stdout)) ? 0 : 1;
}
