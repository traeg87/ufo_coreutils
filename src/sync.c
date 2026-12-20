#include "cu.h"

#include <unistd.h>

int main(int argc, char **argv)
{
    (void)argc;
    cu_init(argv[0]);
    sync();
    return 0;
}
