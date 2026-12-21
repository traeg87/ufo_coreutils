/*
 * Forced-include compatibility header for building ufo_coreutils with alibc.
 *
 * Include the system headers first, then alibc headers, then map the standard
 * POSIX names that alibc implements.  The alibc headers must be included before
 * the aliases so they keep their real prototypes.
 */
#ifndef CU_ALIBC_COMPAT_H
#define CU_ALIBC_COMPAT_H

/* System headers used by the utilities. */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <float.h>
#include <grp.h>
#include <inttypes.h>
#include <limits.h>
#include <locale.h>
#include <pwd.h>
#include <regex.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <utmp.h>
#include <utmpx.h>
#include <wchar.h>

/* alibc headers (before the standard-name aliases).  Do not include
 * alibc/errno.h: it redirects errno to alibc_errno, while the POSIX glue
 * functions report errors through the system errno. */
#include "alibc/string.h"
#include "alibc/stdlib.h"
#include "alibc/ctype.h"
#include "alibc/fs.h"
#include "alibc/unistd.h"
#include "alibc/process.h"
#include "alibc/time.h"
#include "alibc/getopt.h"
#include "alibc/stdio.h"
#include "alibc/signal.h"
#include "alibc/termios.h"
#include "alibc/regex.h"
#include "alibc/locale.h"
#include "alibc/wchar.h"
#include "alibc/wctype.h"
#include "alibc/pwd.h"
#include "alibc/grp.h"
#include "alibc/utmp.h"
#include "alibc/utmpx.h"
#include "alibc/sys/statvfs.h"
#include "alibc/sys/ioctl.h"
#include "alibc/sys/resource.h"
#include "alibc/poll.h"
#include "alibc/sys/select.h"
#include "alibc/sys/socket.h"
#include "alibc/netinet/in.h"
#include "alibc/arpa/inet.h"
#include "alibc/netdb.h"
#include "alibc/dlfcn.h"
#include "alibc/pthread.h"

/* Compatibility wrappers implemented in alibc_compat.c. */
int compat_alibc_open(const char *path, int flags, ...);
int compat_alibc_execvp(const char *file, char *const argv[]);
uid_t compat_alibc_getuid(void);
gid_t compat_alibc_getgid(void);
uid_t compat_alibc_geteuid(void);
gid_t compat_alibc_getegid(void);
char *compat_alibc_getcwd(char *buf, size_t size);
DIR *compat_alibc_opendir(const char *path);
struct dirent *compat_alibc_readdir(DIR *dir);
int compat_alibc_closedir(DIR *dir);
int compat_alibc_sigaction(int sig, const struct sigaction *act, struct sigaction *oact);
int compat_alibc_sigemptyset(sigset_t *set);
int compat_alibc_sigfillset(sigset_t *set);
int compat_alibc_sigaddset(sigset_t *set, int sig);
int compat_alibc_sigdelset(sigset_t *set, int sig);
int compat_alibc_sigismember(const sigset_t *set, int sig);

/* Memory allocation. */
#define malloc(n) alibc_malloc(n)
#define calloc(n, s) alibc_calloc((n), (s))
#define realloc(p, n) alibc_realloc((p), (n))
#define free(p) alibc_free(p)
#define aligned_alloc(a, n) alibc_aligned_alloc((a), (n))

/* String and memory functions. */
#define strlen(s) alibc_strlen(s)
#define strcpy(d, s) alibc_strcpy((d), (s))
#define strncpy(d, s, n) alibc_strncpy((d), (s), (n))
#define strcat(d, s) alibc_strcat((d), (s))
#define strncat(d, s, n) alibc_strncat((d), (s), (n))
#define strcmp(a, b) alibc_strcmp((a), (b))
#define strncmp(a, b, n) alibc_strncmp((a), (b), (n))
#define strchr(s, c) alibc_strchr((s), (c))
#define strrchr(s, c) alibc_strrchr((s), (c))
#define strstr(h, n) alibc_strstr((h), (n))
#define memcpy(d, s, n) alibc_memcpy((d), (s), (n))
#define memmove(d, s, n) alibc_memmove((d), (s), (n))
#define memset(d, c, n) alibc_memset((d), (c), (n))
#define memcmp(a, b, n) alibc_memcmp((a), (b), (n))
#define memchr(s, c, n) alibc_memchr((s), (c), (n))
#define strdup(s) alibc_strdup(s)
#define strndup(s, n) alibc_strndup((s), (n))
#define strspn(s, a) alibc_strspn((s), (a))
#define strcspn(s, r) alibc_strcspn((s), (r))
#define strpbrk(s, a) alibc_strpbrk((s), (a))
#define strtok(s, d) alibc_strtok((s), (d))
#define strtok_r(s, d, p) alibc_strtok_r((s), (d), (p))
#define strsep(p, d) alibc_strsep((p), (d))
#define strcoll(a, b) alibc_strcoll((a), (b))
#define strxfrm(d, s, n) alibc_strxfrm((d), (s), (n))
#define strerror(e) alibc_strerror(e)
#define stpcpy(d, s) alibc_stpcpy((d), (s))
#define stpncpy(d, s, n) alibc_stpncpy((d), (s), (n))

/* General utilities.  Numeric parsers stay with the system libc so ERANGE
 * and overflow behavior match the host. */
#define getenv(n) alibc_getenv(n)
#define setenv(n, v, o) alibc_setenv((n), (v), (o))
#define unsetenv(n) alibc_unsetenv(n)
#define abs(x) alibc_abs(x)
#define labs(x) alibc_labs(x)
#define llabs(x) alibc_llabs(x)
#define qsort(b, n, s, c) alibc_qsort((b), (n), (s), (c))
#define bsearch(k, b, n, s, c) alibc_bsearch((k), (b), (n), (s), (c))
#define srand(s) alibc_srand(s)
#define rand() alibc_rand()

/* Ctype subset implemented by alibc. */
#undef isalpha
#undef isdigit
#undef isalnum
#undef isspace
#undef isupper
#undef islower
#undef isprint
#undef tolower
#undef toupper
#define isalpha(c) alibc_isalpha(c)
#define isdigit(c) alibc_isdigit(c)
#define isalnum(c) alibc_isalnum(c)
#define isspace(c) alibc_isspace(c)
#define isupper(c) alibc_isupper(c)
#define islower(c) alibc_islower(c)
#define isprint(c) alibc_isprint(c)
#define tolower(c) alibc_tolower(c)
#define toupper(c) alibc_toupper(c)

/* File and directory operations. */
#define open(...) compat_alibc_open(__VA_ARGS__)
#define creat(p, m) alibc_creat((p), (m))
#define close(fd) alibc_close(fd)
#define read(fd, b, n) alibc_read((fd), (b), (n))
#define write(fd, b, n) alibc_write((fd), (b), (n))
#define lseek(fd, o, w) alibc_lseek((fd), (long)(o), (w))
#define pipe(f) alibc_pipe(f)
#define dup(fd) alibc_dup(fd)
#define dup2(o, n) alibc_dup2((o), (n))
#define getcwd(b, n) compat_alibc_getcwd((b), (n))
#define chdir(p) alibc_chdir(p)
#define fchdir(fd) alibc_fchdir(fd)
#define access(p, m) alibc_access((p), (m))
#define readlink(p, b, n) alibc_readlink((p), (b), (n))
#define opendir(p) compat_alibc_opendir(p)
#define readdir(d) compat_alibc_readdir(d)
#define closedir(d) compat_alibc_closedir(d)
#define mkdir(p, m) alibc_mkdir((p), (m))
#define rmdir(p) alibc_rmdir(p)
#define unlink(p) alibc_unlink(p)
#define rename(a, b) alibc_rename((a), (b))
#define link(a, b) alibc_link((a), (b))
#define symlink(a, b) alibc_symlink((a), (b))
#define chmod(p, m) alibc_chmod((p), (m))
#define fchmod(fd, m) alibc_fchmod((fd), (m))
#define chown(p, u, g) alibc_chown((p), (u), (g))
#define fchown(fd, u, g) alibc_fchown((fd), (u), (g))
#define lchown(p, u, g) alibc_lchown((p), (u), (g))
#define umask(m) alibc_umask(m)
#define mkfifo(p, m) alibc_mkfifo((p), (m))
#define ftruncate(fd, n) alibc_ftruncate((fd), (long)(n))
#define truncate(p, n) alibc_truncate((p), (long)(n))
#define fsync(fd) alibc_fsync(fd)
#define fdatasync(fd) alibc_fdatasync(fd)
#define isatty(fd) alibc_isatty(fd)
#define ttyname(fd) alibc_ttyname(fd)
#define mkstemp(t) alibc_mkstemp(t)
#define mkdtemp(t) alibc_mkdtemp(t)

/* Process functions. */
#define fork() alibc_fork()
#define execvp(f, a) compat_alibc_execvp((f), (a))
#define waitpid(p, s, o) alibc_waitpid((p), (s), (o))
#define getpid() alibc_getpid()
#define getppid() alibc_getppid()
#define kill(p, s) alibc_kill((p), (s))
#define setsid() alibc_setsid()
#define setpgid(p, g) alibc_setpgid((p), (g))
#define getpgid(p) alibc_getpgid(p)
#define getpgrp() alibc_getpgrp()
#define getuid() compat_alibc_getuid()
#define getgid() compat_alibc_getgid()
#define geteuid() compat_alibc_geteuid()
#define getegid() compat_alibc_getegid()

/* Time calls that alibc forwards to the system clock.  Local-time and
 * formatting calls stay with the system libc so TZ handling is preserved. */
#define clock_gettime(c, t) alibc_clock_gettime((c), (t))
#define nanosleep(r, rem) alibc_nanosleep((r), (rem))

/* getopt variables and function. */
#define getopt(a, v, s) alibc_getopt((a), (v), (s))
#define optarg alibc_optarg
#define optind alibc_optind
#define opterr alibc_opterr
#define optopt alibc_optopt

/* Signals: the standard struct sigaction differs from alibc's layout, so
 * compat wrappers convert it.  Signal sets use standard sigset_t. */
#define sigaction(s, a, o) compat_alibc_sigaction((s), (a), (o))
#undef sigemptyset
#undef sigfillset
#undef sigaddset
#undef sigdelset
#undef sigismember
#define sigemptyset(s) compat_alibc_sigemptyset(s)
#define sigfillset(s) compat_alibc_sigfillset(s)
#define sigaddset(s, n) compat_alibc_sigaddset((s), (n))
#define sigdelset(s, n) compat_alibc_sigdelset((s), (n))
#define sigismember(s, n) compat_alibc_sigismember((s), (n))
#undef signal
#undef raise
#define signal(s, h) alibc_signal((s), (h))
#define raise(s) alibc_raise(s)

/* Termios (struct termios is shared with the system header). */
#undef tcgetattr
#undef tcsetattr
#undef tcsendbreak
#undef tcdrain
#undef tcflush
#undef tcflow
#undef tcgetpgrp
#undef tcsetpgrp
#undef cfgetispeed
#undef cfgetospeed
#undef cfsetispeed
#undef cfsetospeed
#undef cfmakeraw
#define tcgetattr(fd, t) alibc_tcgetattr((fd), (t))
#define tcsetattr(fd, a, t) alibc_tcsetattr((fd), (a), (t))
#define tcsendbreak(fd, d) alibc_tcsendbreak((fd), (d))
#define tcdrain(fd) alibc_tcdrain(fd)
#define tcflush(fd, q) alibc_tcflush((fd), (q))
#define tcflow(fd, a) alibc_tcflow((fd), (a))
#define tcgetpgrp(fd) alibc_tcgetpgrp(fd)
#define tcsetpgrp(fd, p) alibc_tcsetpgrp((fd), (p))
#define cfgetispeed(t) alibc_cfgetispeed(t)
#define cfgetospeed(t) alibc_cfgetospeed(t)
#define cfsetispeed(t, s) alibc_cfsetispeed((t), (s))
#define cfsetospeed(t, s) alibc_cfsetospeed((t), (s))
#define cfmakeraw(t) alibc_cfmakeraw(t)

/* POSIX regex (alibc uses its own compiled object type). */
#undef regex_t
#undef regoff_t
#undef regmatch_t
#define regex_t alibc_regex_t
#define regoff_t alibc_regoff_t
#define regmatch_t alibc_regmatch_t
#define regcomp(p, s, f) alibc_regcomp((p), (s), (f))
#define regexec(p, s, n, m, f) alibc_regexec((p), (s), (n), (m), (f))
#define regfree(p) alibc_regfree(p)
#define regerror(e, p, b, n) alibc_regerror((e), (p), (b), (n))

/* Locale and wide characters. */
#undef setlocale
#undef localeconv
#undef nl_langinfo
#define setlocale(c, l) alibc_setlocale((c), (l))
#define localeconv() alibc_localeconv()
#define nl_langinfo(i) alibc_nl_langinfo(i)
#undef mbrtowc
#undef wcrtomb
#undef mbstowcs
#undef wcstombs
#undef mbtowc
#undef wctomb
#undef wcwidth
#define mbrtowc(p, s, n, st) alibc_mbrtowc((p), (s), (n), (st))
#define wcrtomb(s, wc, st) alibc_wcrtomb((s), (wc), (st))
#define mbstowcs(d, s, n) alibc_mbstowcs((d), (s), (n))
#define wcstombs(d, s, n) alibc_wcstombs((d), (s), (n))
#define mbtowc(p, s, n) alibc_mbtowc((p), (s), (n))
#define wctomb(s, wc) alibc_wctomb((s), (wc))
#define wcwidth(c) alibc_wcwidth(c)
#undef iswalpha
#undef iswdigit
#undef iswalnum
#undef iswspace
#undef iswupper
#undef iswlower
#undef iswprint
#undef iswpunct
#undef iswgraph
#undef iswcntrl
#undef iswblank
#undef iswxdigit
#undef towlower
#undef towupper
#define iswalpha(c) alibc_iswalpha(c)
#define iswdigit(c) alibc_iswdigit(c)
#define iswalnum(c) alibc_iswalnum(c)
#define iswspace(c) alibc_iswspace(c)
#define iswupper(c) alibc_iswupper(c)
#define iswlower(c) alibc_iswlower(c)
#define iswprint(c) alibc_iswprint(c)
#define iswpunct(c) alibc_iswpunct(c)
#define iswgraph(c) alibc_iswgraph(c)
#define iswcntrl(c) alibc_iswcntrl(c)
#define iswblank(c) alibc_iswblank(c)
#define iswxdigit(c) alibc_iswxdigit(c)
#define towlower(c) alibc_towlower(c)
#define towupper(c) alibc_towupper(c)

/* User and group databases. */
#define getpwent() alibc_getpwent()
#define setpwent() alibc_setpwent()
#define endpwent() alibc_endpwent()
#define getpwnam(n) alibc_getpwnam(n)
#define getpwuid(u) alibc_getpwuid(u)
#define getpwnam_r(n, p, b, l, r) alibc_getpwnam_r((n), (p), (b), (l), (r))
#define getpwuid_r(u, p, b, l, r) alibc_getpwuid_r((u), (p), (b), (l), (r))
#define getgrent() alibc_getgrent()
#define setgrent() alibc_setgrent()
#define endgrent() alibc_endgrent()
#define getgrnam(n) alibc_getgrnam(n)
#define getgrgid(g) alibc_getgrgid(g)
#define getgrnam_r(n, p, b, l, r) alibc_getgrnam_r((n), (p), (b), (l), (r))
#define getgrgid_r(g, p, b, l, r) alibc_getgrgid_r((g), (p), (b), (l), (r))

/* utmp and utmpx. */
#define setutent() alibc_setutent()
#define endutent() alibc_endutent()
#define getutent() alibc_getutent()
#define getutid(i) alibc_getutid(i)
#define getutline(l) alibc_getutline(l)
#define pututline(u) alibc_pututline(u)
#define utmpname(n) alibc_utmpname(n)
#define setutxent() alibc_setutxent()
#define endutxent() alibc_endutxent()
#define getutxent() alibc_getutxent()
#define getutxid(i) alibc_getutxid(i)
#define getutxline(l) alibc_getutxline(l)
#define pututxline(u) alibc_pututxline(u)
#define utmpxname(n) alibc_utmpxname(n)

/* File system statistics, resources, ioctl, poll and select. */
#undef statvfs
#undef fstatvfs
#define statvfs(p, b) alibc_statvfs((p), (b))
#define fstatvfs(f, b) alibc_fstatvfs((f), (b))
#undef getrlimit
#undef setrlimit
#undef getrusage
#define getrlimit(r, l) alibc_getrlimit((r), (l))
#define setrlimit(r, l) alibc_setrlimit((r), (l))
#define getrusage(w, u) alibc_getrusage((w), (u))
#undef ioctl
#define ioctl(f, r, a) alibc_ioctl((f), (r), (a))
#undef poll
#define poll(f, n, t) alibc_poll((f), (n), (t))
#undef select
#define select(n, r, w, e, t) alibc_select((n), (r), (w), (e), (t))

/* Sockets, address conversion and name resolution. */
#undef socket
#undef socketpair
#undef bind
#undef listen
#undef accept
#undef connect
#undef shutdown
#undef send
#undef recv
#undef sendto
#undef recvfrom
#undef getsockname
#undef getpeername
#undef setsockopt
#undef getsockopt
#define socket(d, t, p) alibc_socket((d), (t), (p))
#define socketpair(d, t, p, s) alibc_socketpair((d), (t), (p), (s))
#define bind(f, a, l) alibc_bind((f), (a), (l))
#define listen(f, b) alibc_listen((f), (b))
#define accept(f, a, l) alibc_accept((f), (a), (l))
#define connect(f, a, l) alibc_connect((f), (a), (l))
#define shutdown(f, h) alibc_shutdown((f), (h))
#define send(f, b, l, g) alibc_send((f), (b), (l), (g))
#define recv(f, b, l, g) alibc_recv((f), (b), (l), (g))
#define sendto(f, b, l, g, a, al) alibc_sendto((f), (b), (l), (g), (a), (al))
#define recvfrom(f, b, l, g, a, al) alibc_recvfrom((f), (b), (l), (g), (a), (al))
#define getsockname(f, a, l) alibc_getsockname((f), (a), (l))
#define getpeername(f, a, l) alibc_getpeername((f), (a), (l))
#define setsockopt(f, lv, o, v, l) alibc_setsockopt((f), (lv), (o), (v), (l))
#define getsockopt(f, lv, o, v, l) alibc_getsockopt((f), (lv), (o), (v), (l))
#undef htons
#undef ntohs
#undef htonl
#undef ntohl
#define htons(v) alibc_htons(v)
#define ntohs(v) alibc_ntohs(v)
#define htonl(v) alibc_htonl(v)
#define ntohl(v) alibc_ntohl(v)
#undef inet_pton
#undef inet_ntop
#undef inet_addr
#undef inet_aton
#undef inet_ntoa
#define inet_pton(a, s, d) alibc_inet_pton((a), (s), (d))
#define inet_ntop(a, s, d, l) alibc_inet_ntop((a), (s), (d), (l))
#define inet_addr(s) alibc_inet_addr(s)
#define inet_aton(s, a) alibc_inet_aton((s), (a))
#define inet_ntoa(a) alibc_inet_ntoa(a)
#undef getaddrinfo
#undef freeaddrinfo
#undef gai_strerror
#undef gethostbyname
#undef gethostbyaddr
#define getaddrinfo(n, s, h, r) alibc_getaddrinfo((n), (s), (h), (r))
#define freeaddrinfo(r) alibc_freeaddrinfo(r)
#define gai_strerror(e) alibc_gai_strerror(e)
#define gethostbyname(n) alibc_gethostbyname(n)
#define gethostbyaddr(a, l, t) alibc_gethostbyaddr((a), (l), (t))

/* Dynamic loading. */
#undef dlopen
#undef dlclose
#undef dlsym
#undef dlerror
#define dlopen(f, g) alibc_dlopen((f), (g))
#define dlclose(h) alibc_dlclose(h)
#define dlsym(h, s) alibc_dlsym((h), (s))
#define dlerror() alibc_dlerror()

/* Time and numeric parsing that alibc implements. */
#undef time
#define time(t) alibc_time(t)
#undef difftime
#define difftime(a, b) alibc_difftime((a), (b))
#undef strptime
#define strptime(s, f, t) alibc_strptime((s), (f), (t))
#undef strtol
#undef strtoul
#undef strtoll
#undef strtoull
#undef strtod
#undef strtof
#undef strtold
#undef atoi
#undef atol
#undef atof
#define strtol(n, e, b) alibc_strtol((n), (e), (b))
#define strtoul(n, e, b) alibc_strtoul((n), (e), (b))
#define strtoll(n, e, b) alibc_strtoll((n), (e), (b))
#define strtoull(n, e, b) alibc_strtoull((n), (e), (b))
#define strtod(n, e) alibc_strtod((n), (e))
#define strtof(n, e) alibc_strtof((n), (e))
#define strtold(n, e) alibc_strtold((n), (e))
#define atoi(n) alibc_atoi(n)
#define atol(n) alibc_atol(n)
#define atof(n) alibc_atof(n)
#undef sysconf
#define sysconf(n) alibc_sysconf(n)

#endif
