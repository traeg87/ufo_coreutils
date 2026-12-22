#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static long portable_hostid(void)
{
    long id = gethostid();
    if (id != 0) return id;

    {
        int fd = open("/etc/hostid", O_RDONLY);
        if (fd >= 0) {
            uint32_t v = 0;
            ssize_t n = read(fd, &v, sizeof v);
            close(fd);
            if (n == (ssize_t)sizeof v) return (long)(int32_t)v;
        }
    }
    {
        char host[256];
        if (gethostname(host, sizeof host) == 0 && host[0] != '\0') {
            struct addrinfo hints, *res = NULL;
            memset(&hints, 0, sizeof hints);
            hints.ai_family = AF_INET;
            if (getaddrinfo(host, NULL, &hints, &res) == 0 && res) {
                struct addrinfo *ai;
                for (ai = res; ai; ai = ai->ai_next) {
                    if (ai->ai_family == AF_INET &&
                        ai->ai_addrlen >= sizeof(struct sockaddr_in)) {
                        const struct sockaddr_in *sin =
                            (const struct sockaddr_in *)(const void *)ai->ai_addr;
                        uint32_t v = sin->sin_addr.s_addr;
                        freeaddrinfo(res);
                        v = (v << 16) | (v >> 16);
                        return (long)(int32_t)v;
                    }
                }
                freeaddrinfo(res);
            }
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int opt;
    long id;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "")) != -1) {
        (void)opt;
        return 1;
    }
    if (optind != argc) {
        cu_error(1, 0, "extra operand '%s'", argv[optind]);
        return 1;
    }
    id = portable_hostid();
    printf("%08lx\n", (unsigned long)id & 0xffffffffUL);
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(1, errno, "write error");
        return 1;
    }
    return 0;
}
