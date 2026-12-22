#include "cu.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int suffix_len = 2;
static unsigned long long suffix_index;
static const char *out_prefix = "x";
static int out_fd = -1;
static char *out_name;
static int status = 0;
static int elide_flag, unbuffered_flag;
static char record_sep = '\n';
#define OUTBUF_SZ 65536
static unsigned char outbuf[OUTBUF_SZ];
static size_t outbuf_len;

static int flush_out(void)
{
    size_t off = 0;
    if (out_fd < 0 || outbuf_len == 0) return 0;
    while (off < outbuf_len) {
        ssize_t n = write(out_fd, outbuf + off, outbuf_len - off);
        if (n < 0) {
            if (errno == EINTR) continue;
            cu_error(0, errno, "write error on '%s'", out_name);
            status = 1;
            outbuf_len = 0;
            return -1;
        }
        off += (size_t)n;
    }
    outbuf_len = 0;
    return 0;
}

static int next_output(void)
{
    unsigned long long v = suffix_index++;
    int i;
    size_t plen = strlen(out_prefix);
    char *name;

    if (out_fd >= 0) {
        int flush_rc = flush_out();
        if (close(out_fd) != 0) { cu_error(0, errno, "write error"); status = 1; }
        out_fd = -1;
        if (flush_rc != 0) return -1;
    }
    if ((size_t)suffix_len > SIZE_MAX - plen - 1) {
        cu_error(0, 0, "suffix length too large");
        status = 1;
        return -1;
    }
    name = cu_xmalloc(plen + (size_t)suffix_len + 1);
    memcpy(name, out_prefix, plen);
    for (i = suffix_len - 1; i >= 0; i--) {
        name[plen + (size_t)i] = (char)('a' + (v % 26));
        v /= 26;
    }
    name[plen + (size_t)suffix_len] = '\0';
    if (v != 0) {
        cu_error(0, 0, "output file suffixes exhausted");
        free(name);
        status = 1;
        return -1;
    }
    out_fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (out_fd < 0) {
        cu_error(0, errno, "%s", name);
        free(name);
        status = 1;
        return -1;
    }
    free(out_name);
    out_name = name;
    return 0;
}

static int write_out(const void *buf, size_t len)
{
    const unsigned char *p = buf;
    if (len == 0) {
        if (elide_flag) {
            if (out_fd >= 0) {
                int flush_rc = flush_out();
                if (close(out_fd) != 0) { cu_error(0, errno, "write error"); status = 1; }
                out_fd = -1;
                if (flush_rc != 0) return -1;
            }
            return 0;
        }
        return next_output();
    }
    if (out_fd < 0 && next_output() != 0) return -1;
    while (len > 0) {
        size_t space = OUTBUF_SZ - outbuf_len;
        size_t take;
        if (space == 0) {
            if (flush_out() != 0) return -1;
            space = OUTBUF_SZ;
        }
        take = len < space ? len : space;
        memcpy(outbuf + outbuf_len, p, take);
        outbuf_len += take;
        p += take;
        len -= take;
    }
    if (unbuffered_flag && flush_out() != 0) return -1;
    return 0;
}

static int parse_count(const char *s, unsigned long long *out)
{
    char *end;
    unsigned long long v;
    errno = 0;
    if (*s < '0' || *s > '9') return -1;
    v = strtoull(s, &end, 10);
    if (errno || end == s) return -1;
    if (*end == 'k' || *end == 'K') {
        if (v > ULLONG_MAX / 1024ULL) return -1;
        v *= 1024ULL; end++;
    } else if (*end == 'm' || *end == 'M') {
        if (v > ULLONG_MAX / (1024ULL * 1024ULL)) return -1;
        v *= 1024ULL * 1024ULL; end++;
    }
    if (*end != '\0') return -1;
    *out = v;
    return 0;
}

static unsigned char *read_all(FILE *fp, size_t *len_out)
{
    size_t cap = 65536, len = 0;
    unsigned char *buf = cu_xmalloc(cap);
    for (;;) {
        size_t n;
        if (len == cap) {
            cap *= 2;
            buf = cu_xrealloc(buf, cap);
        }
        n = fread(buf + len, 1, cap - len, fp);
        len += n;
        if (n == 0) break;
    }
    if (ferror(fp)) {
        free(buf);
        return NULL;
    }
    *len_out = len;
    return buf;
}

static int parse_chunk_spec(const char *spec, int *mode, size_t *nchunks,
                            size_t *selected)
{
    const char *slash = strchr(spec, '/');
    char *end;
    unsigned long long val, total;
    *selected = 0;
    if (slash) {
        if (slash == spec) return -1;
        if (slash - spec == 1 && (spec[0] == 'l' || spec[0] == 'r')) {
            *mode = spec[0] == 'l' ? 2 : 3;
            errno = 0;
            total = strtoull(slash + 1, &end, 10);
            if (errno || end == slash + 1 || *end != '\0' || total == 0)
                return -1;
            *nchunks = (size_t)total;
            return 0;
        }
        errno = 0;
        val = strtoull(spec, &end, 10);
        if (errno || end == spec || *end != '/' || val == 0) return -1;
        errno = 0;
        total = strtoull(end + 1, &end, 10);
        if (errno || *end != '\0' || total == 0 || val > total) return -1;
        *mode = 1;
        *selected = (size_t)val;
        *nchunks = (size_t)total;
        return 0;
    }
    if (spec[0] == 'l' || spec[0] == 'r') {
        return -1;
    }
    errno = 0;
    val = strtoull(spec, &end, 10);
    if (errno || end == spec || *end != '\0' || val == 0) return -1;
    *mode = 0;
    *nchunks = (size_t)val;
    return 0;
}

struct chunk_line { const unsigned char *p; size_t len; };

static void write_chunk_all(const unsigned char *data, size_t len, int mode,
                            size_t nchunks, size_t selected)
{
    if (mode == 0 || mode == 1) {
        size_t base = len / nchunks, rem = len % nchunks, off = 0, i;
        for (i = 0; i < nchunks; i++) {
            size_t sz = base + (i < rem ? 1 : 0);
            if (mode == 1) {
                if (i + 1 == selected) {
                    if (sz > 0) fwrite(data + off, 1, sz, stdout);
                    return;
                }
            } else {
                if (write_out("", 0) != 0) return;
                if (sz > 0 && write_out(data + off, sz) != 0) return;
            }
            off += sz;
        }
        return;
    }
    {
        struct chunk_line *lines = NULL;
        size_t nlines = 0, caplines = 0, pos = 0, i, k;
        while (pos < len) {
            size_t start = pos;
            while (pos < len && data[pos] != '\n') pos++;
            if (pos < len) pos++;
            if (nlines == caplines) {
                caplines = caplines ? caplines * 2 : 64;
                lines = cu_xrealloc(lines, caplines * sizeof *lines);
            }
            lines[nlines].p = data + start;
            lines[nlines].len = pos - start;
            nlines++;
        }
        if (mode == 2) {
            size_t base = nlines / nchunks, rem = nlines % nchunks, off = 0;
            for (k = 0; k < nchunks; k++) {
                size_t cnt = base + (k < rem ? 1 : 0);
                if (write_out("", 0) != 0) break;
                for (i = 0; i < cnt && off + i < nlines; i++)
                    if (write_out(lines[off + i].p, lines[off + i].len) != 0) break;
                off += cnt;
            }
        } else {
            for (k = 0; k < nchunks; k++) {
                if (write_out("", 0) != 0) break;
                for (i = k; i < nlines; i += nchunks)
                    if (write_out(lines[i].p, lines[i].len) != 0) break;
            }
        }
        free(lines);
    }
}

int main(int argc, char **argv)
{
    int opt;
    unsigned long long line_count = 1000, byte_count = 0, line_bytes_limit = 0;
    int byte_mode = 0, have_lines = 0, have_bytes = 0, have_line_bytes = 0;
    int chunk_mode = -1;
    size_t nchunks = 0, selected_chunk = 0;
    const char *in_path = NULL;
    FILE *fp = stdin;

    cu_init(argv[0]);
    while ((opt = getopt(argc, argv, "a:b:l:n:eut:C:")) != -1) {
        switch (opt) {
        case 'e': elide_flag = 1; break;
        case 'u': unbuffered_flag = 1; break;
        case 'C':
            if (parse_count(optarg, &line_bytes_limit) != 0 || line_bytes_limit == 0) {
                cu_error(2, 0, "invalid byte count '%s'", optarg);
                return 2;
            }
            have_line_bytes = 1;
            break;
        case 't':
            if (strlen(optarg) != 1) {
                cu_error(2, 0, "multi-character separator '%s'", optarg);
                return 2;
            }
            record_sep = optarg[0];
            break;
        case 'a': {
            long long v;
            if (cu_parse_ll(optarg, &v) != 0 || v < 1 || v > 2147483647LL) {
                cu_error(2, 0, "invalid suffix length '%s'", optarg);
                return 2;
            }
            suffix_len = (int)v;
            break;
        }
        case 'b':
            if (parse_count(optarg, &byte_count) != 0) {
                cu_error(2, 0, "invalid byte count '%s'", optarg);
                return 2;
            }
            byte_mode = 1;
            have_bytes = 1;
            break;
        case 'l': {
            if (parse_count(optarg, &line_count) != 0) {
                cu_error(2, 0, "invalid line count '%s'", optarg);
                return 2;
            }
            byte_mode = 0;
            have_lines = 1;
            break;
        }
        case 'n':
            if (parse_chunk_spec(optarg, &chunk_mode, &nchunks, &selected_chunk) != 0) {
                cu_error(1, 0, "invalid number of chunks '%s'", optarg);
                return 1;
            }
            break;
        default: return 2;
        }
    }
    if ((have_bytes && have_lines) || (have_line_bytes && (have_bytes || have_lines))) {
        cu_error(2, 0, "cannot split in more than one way");
        return 2;
    }
    if (chunk_mode >= 0 && (have_bytes || have_lines || have_line_bytes)) {
        cu_error(1, 0, "cannot split in more than one way");
        return 1;
    }
    if ((byte_mode && byte_count == 0) || line_count == 0) {
        cu_error(2, 0, "count must be greater than zero");
        return 2;
    }
    if (argc - optind > 2) {
        cu_error(2, 0, "usage: split [-l lines] [-a suffix_len] [-b bytes[k|m]] [file [name]]");
        return 2;
    }
    if (optind < argc) in_path = argv[optind];
    if (optind + 1 < argc) out_prefix = argv[optind + 1];
    if (in_path && strcmp(in_path, "-") != 0) {
        fp = fopen(in_path, "rb");
        if (!fp) { cu_error(0, errno, "%s", in_path); return 1; }
    }
    if (chunk_mode >= 0) {
        size_t len = 0;
        unsigned char *data = read_all(fp, &len);
        if (!data) {
            cu_error(0, errno, "%s: read error", in_path ? in_path : "standard input");
            status = 1;
        } else {
            write_chunk_all(data, len, chunk_mode, nchunks, selected_chunk);
            free(data);
        }
        if (chunk_mode == 1 && (fflush(stdout) != 0 || ferror(stdout))) {
            cu_error(0, errno, "write error");
            status = 1;
        }
    } else if (have_line_bytes) {
        char *line = NULL;
        size_t cap = 0;
        ssize_t len;
        int have_cur = 0;
        unsigned long long space = 0;
        while ((len = getdelim(&line, &cap, record_sep, fp)) >= 0) {
            size_t off = 0;
            while (off < (size_t)len) {
                size_t piece;
                if (!have_cur || space == 0) {
                    if (write_out("", 0) != 0) goto lb_done;
                    space = line_bytes_limit;
                    have_cur = 1;
                }
                piece = (size_t)((unsigned long long)((size_t)len - off) < space
                                 ? (size_t)len - off : space);
                if (write_out(line + off, piece) != 0) goto lb_done;
                off += piece;
                space -= piece;
            }
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", in_path ? in_path : "standard input"); status = 1; }
lb_done:
        free(line);
    } else if (byte_mode) {
        char buf[65536];
        unsigned long long remaining = 0;
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, fp)) > 0) {
            size_t off = 0;
            while (off < n) {
                size_t take;
                if (remaining == 0) {
                    if (write_out("", 0) != 0) goto done; /* create file lazily below */
                    remaining = byte_count;
                }
                take = (size_t)((n - off < remaining) ? (n - off) : remaining);
                if (write_out(buf + off, take) != 0) goto done;
                off += take;
                remaining -= take;
            }
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", in_path ? in_path : "standard input"); status = 1; }
    } else {
        char *line = NULL;
        size_t cap = 0;
        ssize_t len;
        unsigned long long count = 0;
        while ((len = getdelim(&line, &cap, record_sep, fp)) >= 0) {
            if (count == 0) {
                if (write_out("", 0) != 0) break;
            }
            if (write_out(line, (size_t)len) != 0) break;
            count++;
            if ((unsigned long long)count >= line_count) count = 0;
        }
        if (ferror(fp)) { cu_error(0, errno, "%s: read error", in_path ? in_path : "standard input"); status = 1; }
        free(line);
    }
done:
    if (out_fd >= 0) {
        if (flush_out() != 0) status = 1;
        if (close(out_fd) != 0) { cu_error(0, errno, "write error on '%s'", out_name); status = 1; }
        out_fd = -1;
    }
    free(out_name);
    if (fp != stdin) fclose(fp);
    return status;
}
