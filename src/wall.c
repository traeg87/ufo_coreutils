#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <utmpx.h>

int main(int argc, char **argv)
{
    int opt, nobanner = 0, status = 0, i;
    const char *group = NULL;
    char *msg = NULL;
    size_t msglen = 0, msgcap = 0;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "gn:t:")) != -1) {
        switch (opt) {
        case 'n': nobanner = 1; break;
        case 'g': group = optarg; break;
        case 't': break;
        default: return 2;
        }
    }
    (void)group;
    if (optind < argc) {
        FILE *fp = fopen(argv[optind], "r");
        if (!fp) {
            size_t len = strlen(argv[optind]);
            msg = cu_xstrdup(argv[optind]);
            msglen = len;
        } else {
            char buf[4096];
            size_t n;
            while ((n = fread(buf, 1, sizeof buf, fp)) > 0) {
                if (msglen + n + 1 > msgcap) {
                    msgcap = msgcap ? msgcap * 2 : 4096;
                    while (msgcap < msglen + n + 1) msgcap *= 2;
                    msg = cu_xrealloc(msg, msgcap);
                }
                memcpy(msg + msglen, buf, n);
                msglen += n;
            }
            fclose(fp);
        }
    } else {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, stdin)) > 0) {
            if (msglen + n + 1 > msgcap) {
                msgcap = msgcap ? msgcap * 2 : 4096;
                while (msgcap < msglen + n + 1) msgcap *= 2;
                msg = cu_xrealloc(msg, msgcap);
            }
            memcpy(msg + msglen, buf, n);
            msglen += n;
        }
    }
    if (!msg) { msg = cu_xstrdup(""); msglen = 0; }
    {
        char banner[512];
        time_t now = time(NULL);
        struct tm *tm = localtime(&now);
        char tbuf[64] = "";
        if (tm) strftime(tbuf, sizeof tbuf, "%H:%M:%S", tm);
        if (!nobanner)
            snprintf(banner, sizeof banner, "\r\nBroadcast message from %s (%s):\r\n\r\n",
                     getenv("USER") ? getenv("USER") : "unknown", tbuf);
        else banner[0] = '\0';
        setutxent();
        {
            struct utmpx *ut;
            while ((ut = getutxent()) != NULL) {
                char path[256];
                int fd;
                if (ut->ut_type != USER_PROCESS || !ut->ut_line[0]) continue;
                snprintf(path, sizeof path, "/dev/%.*s", (int)sizeof ut->ut_line, ut->ut_line);
                fd = open(path, O_WRONLY | O_NOCTTY | O_NONBLOCK);
                if (fd < 0) continue;
                if (banner[0]) {
                    if (write(fd, banner, strlen(banner)) < 0) { /* ignore */ }
                }
                if (msglen > 0) {
                    if (write(fd, msg, msglen) < 0) { /* ignore */ }
                }
                if (msglen == 0 || msg[msglen - 1] != '\n') {
                    if (write(fd, "\r\n", 2) < 0) { /* ignore */ }
                }
                close(fd);
            }
        }
        endutxent();
    }
    free(msg);
    (void)i;
    return status;
}
