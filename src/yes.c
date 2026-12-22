#include "cu.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int i = 1;
    size_t len = 0, cap = 64, pos = 0;
    char *line;

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) i = 2;
    for (; i < argc; i++) len += strlen(argv[i]) + 1;
    if (len == 0) len = 3;
    cap = len + 2;
    line = cu_xmalloc(cap);
    if (i == argc && argc <= 2) {
        memcpy(line, "y\n", 3);
        pos = 2;
    } else {
        int first = 1;
        for (i = (argc > 1 && strcmp(argv[1], "--") == 0) ? 2 : 1; i < argc; i++) {
            size_t l = strlen(argv[i]);
            if (!first) line[pos++] = ' ';
            memcpy(line + pos, argv[i], l);
            pos += l;
            first = 0;
        }
        if (first) line[pos++] = 'y';
        line[pos++] = '\n';
    }
    for (;;) {
        if (cu_write_all(STDOUT_FILENO, line, pos) < 0) {
            cu_error(0, errno, "standard output");
            return 1;
        }
    }
}
