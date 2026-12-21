#include "cu.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int opt;
    long long inc = 10;
    int idx;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "+n:")) != -1) {
        switch (opt) {
        case 'n':
            if (cu_parse_ll(optarg, &inc) != 0) {
                cu_error(2, 0, "invalid increment '%s'", optarg);
                return 2;
            }
            break;
        default: return 2;
        }
    }
    if (inc > INT_MAX) inc = INT_MAX;
    if (inc < INT_MIN) inc = INT_MIN;
    idx = optind;
    if (idx == argc) {
        cu_error(2, 0, "usage: nice [-n increment] utility [argument...]");
        return 2;
    }
    if (nice((int)inc) == -1 && errno != 0) {
        if (errno != 0) {
            /* nice(2) can fail; POSIX still attempts to run the utility. */
        }
    }
    execvp(argv[idx], &argv[idx]);
    {
        int e = errno;
        cu_error(0, e, "%s", argv[idx]);
        return e == ENOENT ? 127 : 126;
    }
}
