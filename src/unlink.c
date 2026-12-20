#include "cu.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int i = 1;
    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) i = 2;
    if (argc - i != 1) {
        cu_error(2, 0, "usage: unlink file");
        return 2;
    }
    if (unlink(argv[i]) != 0) {
        cu_error(0, errno, "%s", argv[i]);
        return 1;
    }
    return 0;
}
