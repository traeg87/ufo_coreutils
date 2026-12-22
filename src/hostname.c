#define _GNU_SOURCE
#include "cu.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#if defined(__linux__) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) || defined(__APPLE__)
#include <ifaddrs.h>
#define CU_HAVE_IFADDRS 1
#else
#define CU_HAVE_IFADDRS 0
#endif

#if defined(__linux__)
extern int sethostname(const char *, size_t);
#else
extern int sethostname(const char *, int);
#endif

static char *get_name(void)
{
    size_t cap = 256;
    for (;;) {
        char *b = cu_xmalloc(cap);
        if (gethostname(b, cap) == 0) {
            b[cap - 1] = '\0';
            return b;
        }
        free(b);
        if (errno != ENAMETOOLONG) return NULL;
        if (cap > 1048576) return NULL;
        cap *= 2;
    }
}

static char *fqdn(const char *name)
{
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_flags = AI_CANONNAME;
    if (getaddrinfo(name, NULL, &hints, &res) == 0 && res) {
        char *out = NULL;
        if (res->ai_canonname) out = cu_xstrdup(res->ai_canonname);
        freeaddrinfo(res);
        if (out) return out;
    }
    return cu_xstrdup(name);
}

int main(int argc, char **argv)
{
    int opt, sflag = 0, fflag = 0, dflag = 0, iflag = 0, Iflag = 0;
    int aflag = 0, Aflag = 0, bflag = 0, yflag = 0;
    const char *file = NULL;
    char *name;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "sdfiIF:aAby")) != -1) {
        switch (opt) {
        case 's': sflag = 1; break;
        case 'f': fflag = 1; break;
        case 'd': dflag = 1; break;
        case 'i': iflag = 1; break;
        case 'I': Iflag = 1; break;
        case 'F': file = optarg; break;
        case 'a': aflag = 1; break;
        case 'A': Aflag = 1; break;
        case 'b': bflag = 1; break;
        case 'y': yflag = 1; break;
        default: return 2;
        }
    }
    (void)bflag;
    if (yflag) {
        char dom[256];
        if (getdomainname(dom, sizeof dom) != 0) { cu_error(0, errno, "getdomainname"); return 1; }
        dom[sizeof(dom) - 1] = '\0';
        if (!*dom || strcmp(dom, "(none)") == 0) {
            cu_error(0, 0, "Local domain name not set");
            return 1;
        }
        puts(dom);
        if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); return 1; }
        return 0;
    }
    if (file) {
        FILE *fp = fopen(file, "r");
        char *line = NULL;
        size_t cap = 0;
        ssize_t n;
        if (!fp) { cu_error(0, errno, "%s", file); return 1; }
        n = getline(&line, &cap, fp);
        fclose(fp);
        if (n < 0) { free(line); cu_error(0, 0, "%s: empty file", file); return 1; }
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r' ||
                         line[n - 1] == ' ' || line[n - 1] == '\t')) line[--n] = '\0';
        if (sethostname(line, (size_t)strlen(line)) != 0) {
            cu_error(0, errno, "cannot set name to '%s'", line);
            free(line);
            return 1;
        }
        free(line);
        return 0;
    }
    if (optind < argc) {
        if (optind + 1 != argc) { cu_error(2, 0, "usage: hostname [options] [name]"); return 2; }
        if (sethostname(argv[optind], (size_t)strlen(argv[optind])) != 0) {
            cu_error(0, errno, "cannot set name to '%s'", argv[optind]);
            return 1;
        }
        return 0;
    }
    if (aflag) {
        struct hostent *he;
        char *nm = get_name();
        if (!nm) { cu_error(0, errno, "gethostname"); return 1; }
        he = gethostbyname(nm);
        if (he && he->h_aliases) {
            char **ap;
            int first = 1;
            for (ap = he->h_aliases; *ap; ap++) {
                if (!first) putchar(' ');
                fputs(*ap, stdout);
                first = 0;
            }
        }
        putchar('\n');
        free(nm);
        if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); return 1; }
        return 0;
    }
    if (Aflag) {
#if CU_HAVE_IFADDRS
        struct ifaddrs *ifa, *p;
        int first = 1;
        if (getifaddrs(&ifa) != 0) { cu_error(0, errno, "getifaddrs"); return 1; }
        for (p = ifa; p; p = p->ifa_next) {
            char host[NI_MAXHOST];
            if (!p->ifa_addr) continue;
            if (p->ifa_flags & IFF_LOOPBACK) continue;
            if (p->ifa_addr->sa_family == AF_INET6 &&
                IN6_IS_ADDR_LINKLOCAL(&((struct sockaddr_in6 *)(void *)p->ifa_addr)->sin6_addr))
                continue;
            if (getnameinfo(p->ifa_addr, p->ifa_addr->sa_family == AF_INET ?
                            sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6),
                            host, sizeof host, NULL, 0, NI_NAMEREQD) != 0)
                continue;
            if (!first) putchar(' ');
            fputs(host, stdout);
            first = 0;
        }
        (void)first;
        freeifaddrs(ifa);
        if (!first) putchar(' ');
        putchar('\n');
#else
        cu_error(1, 0, "-A not supported on this system");
        return 1;
#endif
        if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); return 1; }
        return 0;
    }
    if (Iflag) {
#if CU_HAVE_IFADDRS
        struct ifaddrs *ifa, *p;
        int first = 1;
        if (getifaddrs(&ifa) != 0) { cu_error(0, errno, "getifaddrs"); return 1; }
        for (p = ifa; p; p = p->ifa_next) {
            char buf[INET6_ADDRSTRLEN];
            if (!p->ifa_addr) continue;
            if (p->ifa_addr->sa_family == AF_INET) {
                struct sockaddr_in *sin = (struct sockaddr_in *)(void *)p->ifa_addr;
                if (sin->sin_addr.s_addr == htonl(INADDR_LOOPBACK)) continue;
                if (!inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof buf)) continue;
            } else if (p->ifa_addr->sa_family == AF_INET6) {
                struct sockaddr_in6 *sin6 = (struct sockaddr_in6 *)(void *)p->ifa_addr;
                if (IN6_IS_ADDR_LOOPBACK(&sin6->sin6_addr)) continue;
                if (!inet_ntop(AF_INET6, &sin6->sin6_addr, buf, sizeof buf)) continue;
            } else continue;
            if (!first) putchar(' ');
            fputs(buf, stdout);
            first = 0;
        }
        freeifaddrs(ifa);
        putchar('\n');
#else
        cu_error(1, 0, "-I not supported on this system");
        return 1;
#endif
        if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); return 1; }
        return 0;
    }
    name = get_name();
    if (!name) { cu_error(0, errno, "gethostname"); return 1; }
    if (iflag) {
        struct addrinfo hints, *res = NULL;
        memset(&hints, 0, sizeof hints);
        hints.ai_family = AF_UNSPEC;
        if (getaddrinfo(name, NULL, &hints, &res) != 0 || !res) {
            cu_error(0, 0, "cannot resolve '%s'", name);
            free(name);
            return 1;
        }
        {
            char buf[INET6_ADDRSTRLEN];
            void *addr = NULL;
            if (res->ai_family == AF_INET) addr = &((struct sockaddr_in *)(void *)res->ai_addr)->sin_addr;
            else if (res->ai_family == AF_INET6) addr = &((struct sockaddr_in6 *)(void *)res->ai_addr)->sin6_addr;
            if (!addr || !inet_ntop(res->ai_family, addr, buf, sizeof buf)) {
                freeaddrinfo(res);
                cu_error(0, 0, "cannot resolve '%s'", name);
                free(name);
                return 1;
            }
            puts(buf);
            freeaddrinfo(res);
        }
        free(name);
        if (fflush(stdout) != 0 || ferror(stdout)) { cu_error(0, errno, "write error"); return 1; }
        return 0;
    }
    if (fflag || dflag) {
        char *f = fqdn(name);
        if (sflag) { char *dot = strchr(f, '.'); if (dot) *dot = '\0'; }
        if (dflag) {
            char *dot = strchr(f, '.');
            if (dot) printf("%s\n", dot + 1);
            else putchar('\n');
        } else {
            puts(f);
        }
        free(f);
        free(name);
    } else {
        if (sflag) { char *dot = strchr(name, '.'); if (dot) *dot = '\0'; }
        puts(name);
        free(name);
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        return 1;
    }
    return 0;
}
