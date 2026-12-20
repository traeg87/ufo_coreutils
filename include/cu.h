/* Shared declarations for ufo_coreutils. */
#ifndef CU_H
#define CU_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <stdbool.h>

/* Portable names for the access/modification timestamp fields of struct stat.
 * Apple libc does not expose st_atim/st_mtim under strict POSIX feature macros,
 * so fall back to whole-second st_atime/st_mtime there. */
#if defined(__APPLE__)
#define CU_ST_ATIM(st) ((struct timespec){ (st)->st_atime, 0 })
#define CU_ST_MTIM(st) ((struct timespec){ (st)->st_mtime, 0 })
#else
#define CU_ST_ATIM(st) ((st)->st_atim)
#define CU_ST_MTIM(st) ((st)->st_mtim)
#endif

extern const char *cu_prog;

void cu_init(const char *argv0);

/* Print "prog: message[: strerror]" to stderr. status != 0 exits. */
void cu_error(int status, int errnum, const char *fmt, ...);

void *cu_xmalloc(size_t n);
void *cu_xcalloc(size_t n, size_t size);
void *cu_xrealloc(void *p, size_t n);
char *cu_xstrdup(const char *s);
char *cu_xstrndup(const char *s, size_t n);

/* Raw fd I/O with EINTR handling. Returns bytes done or -1. */
ssize_t cu_write_all(int fd, const void *buf, size_t len);
ssize_t cu_read_all(int fd, void *buf, size_t len);

/* Strict base-10 signed integer parse. Returns 0 on success, -1 on error. */
int cu_parse_ll(const char *s, long long *out);

/* chmod-style mode parser (octal and symbolic). Returns 0 or -1. */
int cu_parse_mode(const char *spec, mode_t base, mode_t umask, mode_t *out);

/* "drwxr-xr-x" style string. out must hold at least 11 bytes. */
void cu_mode_string(mode_t mode, char out[11]);

/* Signal name helpers. Names accepted with or without "SIG". */
int cu_signal_by_name(const char *name);
const char *cu_signal_name(int sig);

/* Read an entire file descriptor into a malloc'd buffer (NUL terminated). */
char *cu_slurp_fd(int fd, size_t *len_out);

/* Write a buffer to a path ("-" means stdout). Returns 0 or -1. */
int cu_write_file(const char *path, const void *data, size_t len, mode_t mode);

/* User/group name lookups with numeric fallback. */
char *cu_uid_name(uid_t uid);
char *cu_gid_name(gid_t gid);

#endif
