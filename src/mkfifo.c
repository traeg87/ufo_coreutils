#include "cu.h"

#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int opt, have_mode = 0, status = 0, i;
    mode_t mode = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "m:")) != -1) {
        switch (opt) {
        case 'm':
            if (cu_parse_mode(optarg, 0666, 0, &mode) != 0) {
                cu_error(2, 0, "invalid mode '%s'", optarg);
                return 2;
            }
            have_mode = 1;
            break;
        default: return 2;
        }
    }
    if (optind == argc) {
        cu_error(2, 0, "usage: mkfifo [-m mode] file...");
        return 2;
    }
    for (i = optind; i < argc; i++) {
        if (mkfifo(argv[i], 0666) != 0) {
            cu_error(0, errno, "'%s'", argv[i]);
            status = 1;
            continue;
        }
        if (have_mode && chmod(argv[i], mode) != 0) {
            cu_error(0, errno, "setting mode of '%s'", argv[i]);
            status = 1;
        }
    }
    return status;
}
