#include "cu.h"

#include <errno.h>
#include <string.h>

int main(int argc, char **argv)
{
    int newline = 1;
    int i = 1;
    int status = 0;

    if (argc > 1 && strcmp(argv[1], "-n") == 0) {
        newline = 0;
        i = 2;
    }
    for (; i < argc; i++) {
        if (i > (newline ? 1 : 2)) {
            if (putchar(' ') == EOF) status = 1;
        }
        if (fputs(argv[i], stdout) == EOF) status = 1;
    }
    if (newline && putchar('\n') == EOF) status = 1;
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
