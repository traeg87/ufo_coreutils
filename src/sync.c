#define _GNU_SOURCE
#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

static int sync_fd(int fd, int data_only)
{
#ifdef SYS_syncfs
    if (!data_only) return (int)syscall(SYS_syncfs, fd);
#else
    (void)data_only;
#endif
#ifdef __linux__
    return fdatasync(fd);
#else
    return fsync(fd);
#endif
}

int main(int argc, char **argv)
{
    int opt, data_only = 0, fs_only = 0, status = 0, i;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "df")) != -1) {
        switch (opt) {
        case 'd': data_only = 1; break;
        case 'f': fs_only = 1; break;
        default: return 1;
        }
    }
    if (optind == argc) {
        sync();
        return 0;
    }
    for (i = optind; i < argc; i++) {
        int fd = open(argv[i], O_RDONLY);
        if (fd < 0) {
            cu_error(0, errno, "%s", argv[i]);
            status = 1;
            continue;
        }
        if (sync_fd(fd, data_only || !fs_only) != 0) {
            cu_error(0, errno, "%s", argv[i]);
            status = 1;
        }
        close(fd);
    }
    return status;
}
