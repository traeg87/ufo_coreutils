#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    struct sigaction sa;
    int fd;

    cu_init(argv[0]);
    if (argc < 2) {
        cu_error(2, 0, "usage: nohup utility [argument...]");
        return 2;
    }
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGHUP, &sa, NULL);

    if (isatty(STDIN_FILENO)) {
        int devnull = open("/dev/null", O_RDONLY);
        if (devnull < 0 || dup2(devnull, STDIN_FILENO) < 0) {
            cu_error(1, errno, "cannot redirect standard input");
            return 1;
        }
        if (devnull > STDERR_FILENO) close(devnull);
    }
    if (isatty(STDOUT_FILENO)) {
        char *home = getenv("HOME");
        fd = open("nohup.out", O_WRONLY | O_CREAT | O_APPEND, 0600);
        if (fd < 0 && (errno == EACCES || errno == EROFS || errno == ENOTDIR) && home) {
            size_t len = strlen(home);
            char *path = cu_xmalloc(len + 12);
            memcpy(path, home, len);
            memcpy(path + len, "/nohup.out", 11);
            fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0600);
            free(path);
        }
        if (fd < 0) {
            cu_error(1, errno, "cannot open nohup.out");
            return 1;
        }
        if (dup2(fd, STDOUT_FILENO) < 0) {
            cu_error(1, errno, "cannot redirect standard output");
            return 1;
        }
        if (fd > STDERR_FILENO) close(fd);
    }
    if (isatty(STDERR_FILENO)) {
        if (dup2(STDOUT_FILENO, STDERR_FILENO) < 0) {
            cu_error(1, errno, "cannot redirect standard error");
            return 1;
        }
    }
    execvp(argv[1], &argv[1]);
    {
        int e = errno;
        cu_error(0, e, "%s", argv[1]);
        return e == ENOENT ? 127 : 126;
    }
}
