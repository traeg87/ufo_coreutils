#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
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

/* algorithm: 0 = classic cksum CRC, 1 = crc32b, 2.. = cu hash algos */
static int algo_type;
static int hash_algo;
static int check_flag, warn_flag, zero_flag;
static unsigned long long length_bits;

static int read_fd_data(int fd, const char *name, unsigned char **out, size_t *outlen,
                        unsigned long long *total)
{
    unsigned char *buf = NULL;
    size_t len = 0, cap = 0;
    for (;;) {
        unsigned char tmp[65536];
        ssize_t r = read(fd, tmp, sizeof tmp);
        if (r < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "%s: read error", name ? name : "-");
            free(buf);
            return -1;
        }
        if (r == 0) break;
        if (len + (size_t)r > cap) {
            cap = cap ? cap * 2 : 65536;
            while (cap < len + (size_t)r) cap *= 2;
            buf = cu_xrealloc(buf, cap);
        }
        memcpy(buf + len, tmp, (size_t)r);
        len += (size_t)r;
    }
    *out = buf;
    *outlen = len;
    if (total) *total = len;
    return 0;
}

static void digest_fd(int fd, const char *name, char *hexout, size_t *outlen,
                      unsigned long long *total)
{
    unsigned char *data = NULL;
    size_t len = 0, i;
    if (read_fd_data(fd, name, &data, &len, total) != 0) {
        hexout[0] = '\0';
        *outlen = 0;
        return;
    }
    if (algo_type == 0) {
        uint32_t crc = 0;
        unsigned long long n;
        for (i = 0; i < len; i++) crc = crc_update(crc, data[i]);
        for (n = len; n != 0; n >>= 8) crc = crc_update(crc, (unsigned char)(n & 0xffu));
        crc = ~crc;
        snprintf(hexout, 32, "%u", crc);
        *outlen = 1;
    } else if (algo_type == 1) {
        uint32_t crc = 0xffffffffu;
        for (i = 0; i < len; i++) {
            uint32_t b = data[i];
            int k;
            crc ^= b;
            for (k = 0; k < 8; k++)
                crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
        }
        crc = ~crc;
        snprintf(hexout, 32, "%u", crc);
        *outlen = 1;
    } else {
        struct cu_hash c;
        unsigned char d[64];
        int n = cu_hash_size(hash_algo);
        cu_hash_init(&c, hash_algo);
        cu_hash_update(&c, data, len);
        cu_hash_final(&c, d);
        for (i = 0; i < (size_t)n; i++)
            sprintf(hexout + i * 2, "%02x", d[i]);
        hexout[n * 2] = '\0';
        *outlen = 2;
    }
    free(data);
}

static const char *algo_upper(void)
{
    switch (hash_algo) {
    case CU_HASH_MD5: return "MD5";
    case CU_HASH_SHA1: return "SHA1";
    case CU_HASH_SHA224: return "SHA224";
    case CU_HASH_SHA256: return "SHA256";
    case CU_HASH_SHA384: return "SHA384";
    default: return "SHA512";
    }
}

static int cksum_one(const char *path)
{
    int fd;
    char hexout[130];
    size_t kind = 0;
    unsigned long long total = 0;
    if (!path || strcmp(path, "-") == 0) fd = STDIN_FILENO;
    else {
        fd = open(path, O_RDONLY);
        if (fd < 0) {
            cu_error(0, errno, "%s", path);
            return -1;
        }
    }
    digest_fd(fd, path, hexout, &kind, &total);
    if (fd != STDIN_FILENO) close(fd);
    if (kind == 0) return -1;
    if (algo_type == 2) {
        const char *nm = path && strcmp(path, "-") != 0 ? path : "-";
        if (length_bits && strlen(hexout) * 4 > length_bits) {
            size_t keep = (size_t)(length_bits / 4);
            hexout[keep] = '\0';
        }
        printf("%s (%s) = %s%c", algo_upper(), nm, hexout, zero_flag ? '\0' : '\n');
    } else if (algo_type == 1) {
        printf("%s %llu", hexout, total);
        if (path && strcmp(path, "-") != 0) printf(" %s", path);
        putchar(zero_flag ? '\0' : '\n');
    } else {
        printf("%s %llu", hexout, total);
        if (path && strcmp(path, "-") != 0) printf(" %s", path);
        putchar(zero_flag ? '\0' : '\n');
    }
    return 0;
}

static int check_list(const char *listpath)
{
    FILE *fp = !listpath || strcmp(listpath, "-") == 0 ? stdin : fopen(listpath, "r");
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    int rc = 0;
    if (!fp) { cu_error(0, errno, "%s", listpath); return 1; }
    while ((len = getline(&line, &cap, fp)) >= 0) {
        char *p = line, *name = NULL, *expect = NULL;
        char got[130];
        size_t kind;
        unsigned long long total;
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' ||
                           line[len - 1] == '\0')) line[--len] = '\0';
        if (!*p) continue;
        if (strchr(p, '(')) {
            char *lp = strchr(p, '('), *rp = strrchr(p, ')'), *eq = strchr(p, '=');
            if (!lp || !rp || !eq || rp > eq) {
                if (warn_flag) fprintf(stderr, "%s: %s: improperly formatted line\n", cu_prog, listpath ? listpath : "-");
                rc = 1;
                continue;
            }
            *rp = '\0';
            name = lp + 1;
            expect = eq + 1;
            while (*expect == ' ' || *expect == '\t') expect++;
            if (strncasecmp(p, "MD5", 3) == 0) { hash_algo = CU_HASH_MD5; algo_type = 2; }
            else if (strncasecmp(p, "SHA1", 4) == 0) { hash_algo = CU_HASH_SHA1; algo_type = 2; }
            else if (strncasecmp(p, "SHA224", 6) == 0) { hash_algo = CU_HASH_SHA224; algo_type = 2; }
            else if (strncasecmp(p, "SHA256", 6) == 0) { hash_algo = CU_HASH_SHA256; algo_type = 2; }
            else if (strncasecmp(p, "SHA384", 6) == 0) { hash_algo = CU_HASH_SHA384; algo_type = 2; }
            else if (strncasecmp(p, "SHA512", 6) == 0) { hash_algo = CU_HASH_SHA512; algo_type = 2; }
        } else {
            char *sp = strchr(p, ' ');
            if (!sp) {
                if (warn_flag) fprintf(stderr, "%s: %s: improperly formatted line\n", cu_prog, listpath ? listpath : "-");
                rc = 1;
                continue;
            }
            *sp = '\0';
            expect = p;
            p = sp + 1;
            sp = strchr(p, ' ');
            if (sp) { *sp = '\0'; p = sp + 1; }
            while (*p == ' ') p++;
            name = p;
        }
        if (!name || !expect || !*name || !*expect) {
            if (warn_flag) fprintf(stderr, "%s: %s: improperly formatted line\n", cu_prog, listpath ? listpath : "-");
            rc = 1;
            continue;
        }
        {
            int fd = strcmp(name, "-") == 0 ? STDIN_FILENO : open(name, O_RDONLY);
            if (fd < 0) {
                cu_error(0, errno, "%s", name);
                rc = 1;
                continue;
            }
            digest_fd(fd, name, got, &kind, &total);
            if (fd != STDIN_FILENO) close(fd);
            if (kind == 0) { rc = 1; continue; }
            if (strcasecmp(got, expect) == 0) {
                printf("%s: OK%c", name, zero_flag ? '\0' : '\n');
            } else {
                printf("%s: FAILED%c", name, zero_flag ? '\0' : '\n');
                rc = 1;
            }
        }
    }
    free(line);
    if (fp != stdin) fclose(fp);
    return rc;
}

int main(int argc, char **argv)
{
    int opt, i, status = 0;
    int nfiles;

    cu_init(argv[0]);
    if (!table_ready) make_table();
    algo_type = 0;
    hash_algo = 0;
    while ((opt = getopt(argc, argv, "a:cl:wz")) != -1) {
        switch (opt) {
        case 'a': {
            const char *a = optarg;
            if (strcmp(a, "crc") == 0) { algo_type = 0; hash_algo = 0; }
            else if (strcmp(a, "crc32b") == 0) { algo_type = 1; hash_algo = 0; }
            else if (strcasecmp(a, "md5") == 0) { algo_type = 2; hash_algo = CU_HASH_MD5; }
            else if (strcasecmp(a, "sha1") == 0) { algo_type = 2; hash_algo = CU_HASH_SHA1; }
            else if (strcasecmp(a, "sha224") == 0) { algo_type = 2; hash_algo = CU_HASH_SHA224; }
            else if (strcasecmp(a, "sha256") == 0) { algo_type = 2; hash_algo = CU_HASH_SHA256; }
            else if (strcasecmp(a, "sha384") == 0) { algo_type = 2; hash_algo = CU_HASH_SHA384; }
            else if (strcasecmp(a, "sha512") == 0) { algo_type = 2; hash_algo = CU_HASH_SHA512; }
            else {
                cu_error(2, 0, "unsupported algorithm '%s'", a);
                return 2;
            }
            break;
        }
        case 'c': check_flag = 1; break;
        case 'l': {
            char *end;
            errno = 0;
            length_bits = strtoull(optarg, &end, 10);
            if (errno || end == optarg || *end != '\0' || length_bits == 0) {
                cu_error(2, 0, "invalid length '%s'", optarg);
                return 2;
            }
            break;
        }
        case 'w': warn_flag = 1; break;
        case 'z': zero_flag = 1; break;
        default: return 2;
        }
    }
    if (check_flag && algo_type < 2) {
        cu_error(1, 0, "--check is not supported with --algorithm={bsd,sysv,crc,crc32b}");
        return 1;
    }
    if (length_bits) {
        cu_error(1, 0, "--length is only supported with --algorithm blake2b, sha2, or sha3");
        return 1;
    }
    nfiles = argc - optind;
    if (check_flag) {
        if (nfiles == 0) status = check_list(NULL);
        else for (i = optind; i < argc; i++) if (check_list(argv[i]) != 0) status = 1;
    } else if (nfiles == 0) {
        if (cksum_one(NULL) != 0) status = 1;
    } else {
        for (i = optind; i < argc; i++) if (cksum_one(argv[i]) != 0) status = 1;
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
