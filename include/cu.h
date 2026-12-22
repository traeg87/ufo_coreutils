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
#define CU_ST_CTIM(st) ((struct timespec){ (st)->st_ctime, 0 })
#else
#define CU_ST_ATIM(st) ((st)->st_atim)
#define CU_ST_MTIM(st) ((st)->st_mtim)
#define CU_ST_CTIM(st) ((st)->st_ctim)
#endif

extern const char *cu_prog;

void cu_init(const char *argv0);
void cu_init_argv(int argc, char **argv);
void cu_handle_early_args(int argc, char **argv);
const char *cu_profile_name(void);
int cu_getopt(int argc, char **argv, const char *optstring);

#if defined(CU_PROFILE_BSD)
#define CU_PROFILE_NAME "bsd"
#elif defined(CU_PROFILE_GNU)
#define CU_PROFILE_NAME "gnu"
#elif defined(CU_PROFILE_POSIX)
#define CU_PROFILE_NAME "posix"
#else
#define CU_PROFILE_NAME "none"
#endif

#ifndef CU_NO_GETOPT_MACRO
#include <unistd.h>
#define getopt cu_getopt
#endif

#ifndef CU_NO_INIT_MACRO
#define cu_init(argv0) cu_init_argv((argc), (argv))
#endif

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

/* Block size from a specific environment variable, then BLOCK_SIZE or
 * BLOCKSIZE. Returns 0 when no valid value is set. */
unsigned long long cu_block_size_env(const char *specific);

/* Read an entire file descriptor into a malloc'd buffer (NUL terminated). */
char *cu_slurp_fd(int fd, size_t *len_out);

/* Write a buffer to a path ("-" means stdout). Returns 0 or -1. */
int cu_write_file(const char *path, const void *data, size_t len, mode_t mode);

/* User/group name lookups with numeric fallback. The result is allocated
 * with malloc and must be freed by the caller. */
char *cu_uid_name(uid_t uid);
char *cu_gid_name(gid_t gid);

/* Message digests. */
enum cu_hash_algo {
    CU_HASH_MD5,
    CU_HASH_SHA1,
    CU_HASH_SHA224,
    CU_HASH_SHA256,
    CU_HASH_SHA384,
    CU_HASH_SHA512
};
struct cu_hash {
    int algo;
    uint32_t h32[8];
    uint64_t h64[8];
    uint64_t len;
    unsigned char buf[128];
    size_t buflen;
};
void cu_hash_init(struct cu_hash *c, int algo);
void cu_hash_update(struct cu_hash *c, const void *data, size_t len);
void cu_hash_final(struct cu_hash *c, unsigned char *out);
int cu_hash_size(int algo);

/* Shared driver for md5sum/sha*sum. */
int cu_hashsum_main(int argc, char **argv, int algo);

/* Shared ls driver used by ls, dir, and vdir. */
int cu_ls_main(int argc, char **argv);

/* Shared base64/base32 driver. codec: 0 = base64, 1 = base32. */
int cu_baseenc_main(int argc, char **argv, int codec);

#endif
