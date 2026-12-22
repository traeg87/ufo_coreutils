#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

static int stty_fd = STDIN_FILENO;

struct bool_opt {
    const char *name;
    int which; /* 0 iflag, 1 oflag, 2 lflag, 3 cflag */
    tcflag_t mask;
};

static const struct bool_opt bools[] = {
    { "ignbrk", 0, IGNBRK }, { "brkint", 0, BRKINT }, { "ignpar", 0, IGNPAR },
    { "parmrk", 0, PARMRK }, { "inpck", 0, INPCK }, { "istrip", 0, ISTRIP },
    { "inlcr", 0, INLCR }, { "igncr", 0, IGNCR }, { "icrnl", 0, ICRNL },
    { "ixon", 0, IXON },
#ifdef IXANY
    { "ixany", 0, IXANY },
#endif
    { "ixoff", 0, IXOFF },
#ifdef IMAXBEL
    { "imaxbel", 0, IMAXBEL },
#endif
#ifdef IUTF8
    { "iutf8", 0, IUTF8 },
#endif
    { "opost", 1, OPOST },
#ifdef OLCUC
    { "olcuc", 1, OLCUC },
#endif
    { "onlcr", 1, ONLCR },
    { "ocrnl", 1, OCRNL }, { "onocr", 1, ONOCR }, { "onlret", 1, ONLRET },
    { "isig", 2, ISIG }, { "icanon", 2, ICANON }, { "echo", 2, ECHO },
    { "echoe", 2, ECHOE }, { "echok", 2, ECHOK }, { "echonl", 2, ECHONL },
    { "noflsh", 2, NOFLSH }, { "tostop", 2, TOSTOP }, { "iexten", 2, IEXTEN },
    { "parenb", 3, PARENB }, { "parodd", 3, PARODD },
    { "cstopb", 3, CSTOPB }, { "cread", 3, CREAD },
    { "hupcl", 3, HUPCL }, { "clocal", 3, CLOCAL },
    { NULL, 0, 0 }
};

struct cc_opt {
    const char *name;
    int idx;
};

static const struct cc_opt ccs[] = {
    { "intr", VINTR }, { "quit", VQUIT }, { "erase", VERASE },
    { "kill", VKILL }, { "eof", VEOF }, { "eol", VEOL },
    { "start", VSTART }, { "stop", VSTOP }, { "susp", VSUSP },
#ifdef VEOL2
    { "eol2", VEOL2 },
#endif
#ifdef VRPRNT
    { "rprnt", VRPRNT },
#endif
#ifdef VWERASE
    { "werase", VWERASE },
#endif
#ifdef VLNEXT
    { "lnext", VLNEXT },
#endif
#ifdef VDISCARD
    { "discard", VDISCARD },
#endif
    { NULL, 0 }
};

struct baud_ent { long num; speed_t sp; };

static const struct baud_ent bauds[] = {
    { 0, B0 }, { 50, B50 }, { 75, B75 }, { 110, B110 }, { 134, B134 },
    { 150, B150 }, { 200, B200 }, { 300, B300 }, { 600, B600 },
    { 1200, B1200 }, { 1800, B1800 }, { 2400, B2400 }, { 4800, B4800 },
    { 9600, B9600 }, { 19200, B19200 }, { 38400, B38400 },
#ifdef B57600
    { 57600, B57600 },
#endif
#ifdef B115200
    { 115200, B115200 },
#endif
#ifdef B230400
    { 230400, B230400 },
#endif
    { -1, B0 }
};

static speed_t num_to_baud(long n)
{
    int i;
    for (i = 0; bauds[i].num >= 0; i++) if (bauds[i].num == n) return bauds[i].sp;
    return (speed_t)-1;
}

static long baud_to_num(speed_t s)
{
    int i;
    for (i = 0; bauds[i].num >= 0; i++) if (bauds[i].sp == s) return bauds[i].num;
    return -1;
}

static int get_baud(struct termios *t)
{
    long v = baud_to_num(cfgetospeed(t));
    if (v >= 0) return (int)v;
    v = baud_to_num(cfgetispeed(t));
    return v >= 0 ? (int)v : 0;
}

static void fmt_cc(unsigned char c, char *buf, size_t cap)
{
    unsigned char v = c;
    if (v == (unsigned char)_POSIX_VDISABLE) { snprintf(buf, cap, "<undef>"); return; }
    if (v == 0x7f) { snprintf(buf, cap, "^?"); return; }
    if (v < 0x20) { snprintf(buf, cap, "^%c", v + '@'); return; }
    if (v == '^') { snprintf(buf, cap, "\\^"); return; }
    snprintf(buf, cap, "%c", v);
}

static void print_all(struct termios *t)
{
    int i;
    int first = 1;
    printf("speed %d baud;", get_baud(t));
#ifdef TIOCGWINSZ
    {
        struct winsize ws;
        if (ioctl(stty_fd, TIOCGWINSZ, &ws) == 0)
            printf(" rows %u; columns %u;", (unsigned)ws.ws_row, (unsigned)ws.ws_col);
    }
#endif
    putchar('\n');
    if ((t->c_cflag & CSIZE) == CS5) fputs("cs5", stdout);
    else if ((t->c_cflag & CSIZE) == CS6) fputs("cs6", stdout);
    else if ((t->c_cflag & CSIZE) == CS7) fputs("cs7", stdout);
    else fputs("cs8", stdout);
    (void)first;
    for (i = 0; bools[i].name; i++) {
        tcflag_t flags = bools[i].which == 0 ? t->c_iflag :
                         bools[i].which == 1 ? t->c_oflag :
                         bools[i].which == 2 ? t->c_lflag : t->c_cflag;
        printf(" %s%s", (flags & bools[i].mask) ? "" : "-", bools[i].name);
    }
    putchar('\n');
    for (i = 0; ccs[i].name; i++) {
        char buf[16];
        fmt_cc((unsigned char)t->c_cc[ccs[i].idx], buf, sizeof buf);
        printf("%s = %s; ", ccs[i].name, buf);
    }
    printf("min = %u; time = %u;\n", (unsigned)t->c_cc[VMIN], (unsigned)t->c_cc[VTIME]);
}

static void print_g(struct termios *t)
{
    int i;
    if ((t->c_cflag & CSIZE) == CS5) printf("cs5 ");
    else if ((t->c_cflag & CSIZE) == CS6) printf("cs6 ");
    else if ((t->c_cflag & CSIZE) == CS7) printf("cs7 ");
    else printf("cs8 ");
    for (i = 0; bools[i].name; i++) {
        tcflag_t flags = bools[i].which == 0 ? t->c_iflag :
                         bools[i].which == 1 ? t->c_oflag :
                         bools[i].which == 2 ? t->c_lflag : t->c_cflag;
        printf("%s%s ", (flags & bools[i].mask) ? "" : "-", bools[i].name);
    }
    for (i = 0; ccs[i].name; i++) {
        char buf[16];
        fmt_cc((unsigned char)t->c_cc[ccs[i].idx], buf, sizeof buf);
        printf("%s %s ", ccs[i].name, buf);
    }
    printf("min %u time %u ",
           (unsigned)t->c_cc[VMIN], (unsigned)t->c_cc[VTIME]);
    {
        long isp = baud_to_num(cfgetispeed(t));
        long osp = baud_to_num(cfgetospeed(t));
        if (isp >= 0) printf("ispeed %ld ", isp);
        if (osp >= 0) printf("ospeed %ld ", osp);
    }
#ifdef TIOCGWINSZ
    {
        struct winsize ws;
        if (ioctl(stty_fd, TIOCGWINSZ, &ws) == 0 &&
            (ws.ws_row != 0 || ws.ws_col != 0))
            printf("rows %u cols %u ", (unsigned)ws.ws_row, (unsigned)ws.ws_col);
    }
#endif
    putchar('\n');
}

static int parse_cc_value(const char *s, unsigned char *out)
{
    if (strcmp(s, "undef") == 0 || strcmp(s, "<undef>") == 0) { *out = (unsigned char)_POSIX_VDISABLE; return 0; }
    if (s[0] == '^' && s[1] != '\0' && s[2] == '\0') {
        unsigned char c = (unsigned char)s[1];
        if (c == '?') { *out = 0x7f; return 0; }
        if (c == '\\') { *out = 0x1c; return 0; }
        if (c == '^') { *out = '^'; return 0; }
        c = (unsigned char)toupper(c);
        if (c >= '@' && c <= '_') { *out = (unsigned char)(c - '@'); return 0; }
        return -1;
    }
    if (s[0] != '\0' && s[1] == '\0') { *out = (unsigned char)s[0]; return 0; }
    return -1;
}

static int apply_token(char **toks, int ntoks, int *pos, struct termios *t, int *changed)
{
    const char *tok = toks[*pos];
    const char *name = tok;
    int neg = 0;
    int i;
    if (tok[0] == '-') { neg = 1; name = tok + 1; }
    if (neg && *name == '\0') return -1;
    if (!neg && strcmp(name, "sane") == 0) {
        t->c_iflag = BRKINT | ICRNL | IXON;
#ifdef IMAXBEL
        t->c_iflag |= IMAXBEL;
#endif
        t->c_oflag = OPOST | ONLCR;
        t->c_lflag = ISIG | ICANON | IEXTEN | ECHO | ECHOE | ECHOK | ECHONL;
#ifdef ECHOCTL
        t->c_lflag |= ECHOCTL;
#endif
#ifdef ECHOKE
        t->c_lflag |= ECHOKE;
#endif
        t->c_cflag &= (tcflag_t)~(PARENB | PARODD | CSTOPB | CSIZE);
        t->c_cflag |= CS8 | CREAD;
        t->c_cc[VINTR] = 0x03; t->c_cc[VQUIT] = 0x1c;
        t->c_cc[VERASE] = 0x7f; t->c_cc[VKILL] = 0x15;
        t->c_cc[VEOF] = 0x04; t->c_cc[VEOL] = (cc_t)_POSIX_VDISABLE;
        t->c_cc[VSTART] = 0x11; t->c_cc[VSTOP] = 0x13;
        t->c_cc[VSUSP] = 0x1a;
#ifdef VWERASE
        t->c_cc[VWERASE] = 0x17;
#endif
#ifdef VLNEXT
        t->c_cc[VLNEXT] = 0x16;
#endif
#ifdef VREPRINT
        t->c_cc[VREPRINT] = 0x12;
#endif
#ifdef VDISCARD
        t->c_cc[VDISCARD] = 0x0f;
#endif
#ifdef VEOL2
        t->c_cc[VEOL2] = (cc_t)_POSIX_VDISABLE;
#endif
        t->c_cc[VMIN] = 1; t->c_cc[VTIME] = 0;
        *changed = 1;
        return 0;
    }
    if (strcmp(name, "raw") == 0 || strcmp(name, "cooked") == 0) {
        int raw = (strcmp(name, "raw") == 0) != neg;
        if (raw) {
            t->c_iflag &= (tcflag_t)~(IGNBRK | BRKINT | IGNPAR | PARMRK | INPCK |
                                      ISTRIP | INLCR | IGNCR | ICRNL | IXON | IXOFF);
#ifdef IXANY
            t->c_iflag &= (tcflag_t)~IXANY;
#endif
#ifdef IMAXBEL
            t->c_iflag &= (tcflag_t)~IMAXBEL;
#endif
            t->c_oflag &= (tcflag_t)~OPOST;
            t->c_lflag &= (tcflag_t)~(ISIG | ICANON | ECHO | ECHOE | ECHOK |
                                      ECHONL | IEXTEN);
            t->c_cc[VMIN] = 1;
            t->c_cc[VTIME] = 0;
        } else {
            t->c_iflag |= BRKINT | ICRNL | IXON;
            t->c_oflag |= OPOST | ONLCR;
            t->c_lflag |= ISIG | ICANON | ECHO | ECHOE | ECHOK | IEXTEN;
        }
        *changed = 1;
        return 0;
    }
    if (strcmp(name, "evenp") == 0 || strcmp(name, "oddp") == 0 ||
        strcmp(name, "parity") == 0) {
        if (neg) {
            t->c_cflag &= (tcflag_t)~(PARENB | PARODD | CSIZE);
            t->c_cflag |= CS8;
        } else {
            t->c_cflag |= PARENB;
            if (strcmp(name, "oddp") == 0) t->c_cflag |= PARODD;
            else t->c_cflag &= (tcflag_t)~PARODD;
            t->c_cflag &= (tcflag_t)~CSIZE;
            t->c_cflag |= CS7;
        }
        *changed = 1;
        return 0;
    }
    if (!neg && strcmp(name, "ek") == 0) {
        t->c_cc[VERASE] = 0x7f;
        t->c_cc[VKILL] = 0x15;
        *changed = 1;
        return 0;
    }
    if (strcmp(name, "cs5") == 0 || strcmp(name, "cs6") == 0 ||
        strcmp(name, "cs7") == 0 || strcmp(name, "cs8") == 0) {
        if (neg) return -1;
        t->c_cflag &= (tcflag_t)~CSIZE;
        if (strcmp(name, "cs5") == 0) t->c_cflag |= CS5;
        else if (strcmp(name, "cs6") == 0) t->c_cflag |= CS6;
        else if (strcmp(name, "cs7") == 0) t->c_cflag |= CS7;
        else t->c_cflag |= CS8;
        *changed = 1;
        return 0;
    }
    for (i = 0; bools[i].name; i++) {
        if (strcmp(name, bools[i].name) == 0) {
            tcflag_t *fp = bools[i].which == 0 ? &t->c_iflag :
                           bools[i].which == 1 ? &t->c_oflag :
                           bools[i].which == 2 ? &t->c_lflag : &t->c_cflag;
            if (neg) *fp &= ~bools[i].mask;
            else *fp |= bools[i].mask;
            *changed = 1;
            return 0;
        }
    }
    if (!neg) {
        for (i = 0; ccs[i].name; i++) {
            if (strcmp(name, ccs[i].name) == 0) {
                unsigned char v;
                if (*pos + 1 >= ntoks) return -1;
                if (parse_cc_value(toks[++(*pos)], &v) != 0) return -1;
                t->c_cc[ccs[i].idx] = v;
                *changed = 1;
                return 0;
            }
        }
    }
    if (!neg && (strcmp(name, "min") == 0 || strcmp(name, "time") == 0 ||
                 strcmp(name, "ispeed") == 0 || strcmp(name, "ospeed") == 0 ||
                 strcmp(name, "rows") == 0 || strcmp(name, "cols") == 0 ||
                 strcmp(name, "speed") == 0)) {
        const char *val;
        char *ep;
        long n;
        if (*pos + 1 >= ntoks) return -1;
        val = toks[++(*pos)];
        errno = 0;
        n = strtol(val, &ep, 10);
        if (errno || *ep != '\0' || n < 0) return -1;
        if ((strcmp(name, "min") == 0 || strcmp(name, "time") == 0) &&
            (unsigned long)n > (unsigned long)UCHAR_MAX) {
            cu_error(0, ERANGE, "invalid integer argument: '%s'", val);
            return -1;
        }
        if (strcmp(name, "min") == 0) { t->c_cc[VMIN] = (cc_t)n; *changed = 1; }
        else if (strcmp(name, "time") == 0) { t->c_cc[VTIME] = (cc_t)n; *changed = 1; }
        else if (strcmp(name, "speed") == 0 || strcmp(name, "ispeed") == 0 || strcmp(name, "ospeed") == 0) {
            speed_t sp = num_to_baud(n);
            if (sp == (speed_t)-1) { cu_error(0, 0, "invalid speed '%s'", val); return -1; }
            if (strcmp(name, "speed") == 0) { cfsetispeed(t, sp); cfsetospeed(t, sp); }
            else if (strcmp(name, "ispeed") == 0) cfsetispeed(t, sp);
            else cfsetospeed(t, sp);
            *changed = 1;
        } else {
#ifdef TIOCSWINSZ
            struct winsize ws;
            if (ioctl(stty_fd, TIOCGWINSZ, &ws) != 0) { cu_error(0, errno, "cannot get window size"); return -1; }
            if (strcmp(name, "rows") == 0) ws.ws_row = (unsigned short)n;
            else ws.ws_col = (unsigned short)n;
            if (ioctl(stty_fd, TIOCSWINSZ, &ws) != 0) { cu_error(0, errno, "cannot set window size"); return -1; }
#else
            (void)n;
            cu_error(0, 0, "window size not supported");
            return -1;
#endif
        }
        return 0;
    }
    if (!neg && isdigit((unsigned char)name[0])) {
        char *ep;
        long n = strtol(name, &ep, 10);
        speed_t sp;
        if (*ep != '\0') return -1;
        sp = num_to_baud(n);
        if (sp == (speed_t)-1) { cu_error(0, 0, "invalid speed '%s'", name); return -1; }
        cfsetispeed(t, sp);
        cfsetospeed(t, sp);
        *changed = 1;
        return 0;
    }
    cu_error(0, 0, "invalid argument '%s'", tok);
    return -1;
}

int main(int argc, char **argv)
{
    int show_all = 0, show_g = 0, had_ops;
    int i, rc = 0, changed = 0;
    int posix;
    struct termios t;

    cu_init(argv[0]);
    posix = strcmp(cu_profile_name(), "posix") == 0;
    i = 1;
    while (i < argc) {
        if (posix && argv[i][0] == '-' && argv[i][1] == '-') {
            cu_error(1, 0, "unrecognized option '%s'", argv[i]);
            return 1;
        }
        if (strcmp(argv[i], "-a") == 0 || (!posix && strcmp(argv[i], "--all") == 0)) { show_all = 1; i++; }
        else if (strcmp(argv[i], "-g") == 0 || (!posix && strcmp(argv[i], "--save") == 0)) { show_g = 1; i++; }
        else if (!posix && (strcmp(argv[i], "-F") == 0 || strcmp(argv[i], "--file") == 0)) {
            int fd;
            if (i + 1 >= argc) { cu_error(1, 0, "option '%s' requires an argument", argv[i]); return 1; }
            fd = open(argv[i + 1], O_RDONLY | O_NONBLOCK);
            if (fd < 0) { cu_error(1, errno, "%s", argv[i + 1]); return 1; }
            stty_fd = fd;
            i += 2;
        }
        else if (!posix && strncmp(argv[i], "--file=", 7) == 0) {
            int fd = open(argv[i] + 7, O_RDONLY | O_NONBLOCK);
            if (fd < 0) { cu_error(1, errno, "%s", argv[i] + 7); return 1; }
            stty_fd = fd;
            i++;
        }
        else if (strcmp(argv[i], "--") == 0) { i++; break; }
        else break;
    }
    had_ops = (i < argc);
    if (show_all && show_g) {
        cu_error(1, 0, "-a and -g are mutually exclusive");
        return 1;
    }
    if (tcgetattr(stty_fd, &t) != 0) {
        cu_error(1, errno, "standard input");
        return 1;
    }
    if (i < argc) {
        char **toks = NULL;
        int ntoks = 0, cap = 0, j, pos = 0;
        size_t total = 1;
        char *all, *p;
        for (j = i; j < argc; j++) total += strlen(argv[j]) + 1;
        all = cu_xmalloc(total);
        all[0] = '\0';
        for (j = i; j < argc; j++) {
            if (j > i) strcat(all, " ");
            strcat(all, argv[j]);
        }
        p = all;
        while (*p) {
            while (*p && isspace((unsigned char)*p)) p++;
            if (!*p) break;
            if (ntoks == cap) {
                cap = cap ? cap * 2 : 16;
                toks = cu_xrealloc(toks, (size_t)cap * sizeof *toks);
            }
            toks[ntoks++] = p;
            while (*p && !isspace((unsigned char)*p)) p++;
            if (*p) *p++ = '\0';
        }
        while (pos < ntoks) {
            if (apply_token(toks, ntoks, &pos, &t, &changed) != 0) { rc = 1; pos++; }
            pos++;
        }
        free(toks);
        free(all);
    }
    if (changed) {
        if (tcsetattr(stty_fd, TCSADRAIN, &t) != 0) {
            cu_error(1, errno, "standard input");
            return 1;
        }
    }
    if (rc != 0) return rc;
    if (show_all) print_all(&t);
    else if (show_g) print_g(&t);
    else if (!had_ops) printf("speed %d baud;\n", get_baud(&t));
    if ((fflush(stdout) != 0 || ferror(stdout))) { cu_error(0, errno, "write error"); return 1; }
    return 0;
}
