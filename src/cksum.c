#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

static uint32_t table[256];
static int table_ready = 0;

static void make_table(void)
{
    uint32_t i;
    for (i = 0; i < 256; i++) {
        uint32_t c = i << 24;
        int k;
        for (k = 0; k < 8; k++)
            c = (c & 0x80000000u) ? (c << 1) ^ 0x04c11db7u : (c << 1);
        table[i] = c;
    }
    table_ready = 1;
}

static uint32_t crc_update(uint32_t crc, unsigned char b)
{
    return (crc << 8) ^ table[((crc >> 24) ^ b) & 0xffu];
}

static int cksum_fd(int fd, const char *name)
{
    unsigned char buf[65536];
    uint32_t crc = 0;
    unsigned long long total = 0;
    unsigned long long n;
    ssize_t r;

    for (;;) {
        r = read(fd, buf, sizeof buf);
        if (r < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "%s: read error", name);
            return -1;
        }
        if (r == 0) break;
        total += (unsigned long long)r;
        {
            ssize_t i;
            for (i = 0; i < r; i++) crc = crc_update(crc, buf[i]);
        }
    }
    for (n = total; n != 0; n >>= 8)
        crc = crc_update(crc, (unsigned char)(n & 0xffu));
    crc = ~crc;
    printf("%u %llu", crc, total);
    if (name) printf(" %s", name);
    putchar('\n');
    return 0;
}

int main(int argc, char **argv)
{
    int i, status = 0;
    int nfiles;

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "--") == 0) {
        argv++;
        argc--;
    }
    if (!table_ready) make_table();
    nfiles = argc - 1;
    if (nfiles == 0) {
        if (cksum_fd(STDIN_FILENO, NULL) != 0) status = 1;
    } else {
        for (i = 1; i < argc; i++) {
            int fd;
            if (strcmp(argv[i], "-") == 0) {
                if (cksum_fd(STDIN_FILENO, NULL) != 0) status = 1;
                continue;
            }
            fd = open(argv[i], O_RDONLY);
            if (fd < 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
                continue;
            }
            if (cksum_fd(fd, argv[i]) != 0) status = 1;
            if (close(fd) != 0) {
                cu_error(0, errno, "%s", argv[i]);
                status = 1;
            }
        }
    }
    if ((fflush(stdout) != 0 || ferror(stdout))) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
