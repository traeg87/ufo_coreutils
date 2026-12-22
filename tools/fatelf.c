/*
 * Small FatELF helper for the ufo_coreutils build.
 *
 * FatELF format version 1, as defined by the FatELF specification:
 *   header:  magic (u32 LE 0x1F0E70FA), version (u16 LE 1),
 *            num_records (u8), reserved (u8)
 *   record:  machine (u16 LE), osabi (u8), osabi_version (u8),
 *            word_size (u8: 1=32-bit, 2=64-bit), byte_order (u8: 0=MSB, 1=LSB),
 *            reserved0 (u8), reserved1 (u8), offset (u64 LE), size (u64 LE)
 *
 * Usage:
 *   fatelf glue OUTPUT ELF...
 *   fatelf verify FILE
 *   fatelf extract FILE 64|32 OUTPUT
 */
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64

#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#define FATELF_MAGIC 0x1F0E70FAu
#define FATELF_VERSION 1
#define FATELF_ALIGN 4096u
#define MAX_RECORDS 255u

#define ELFCLASS32 1
#define ELFCLASS64 2
#define ELFDATA2LSB 1
#define ELFDATA2MSB 2

struct image {
    char *path;
    unsigned char elfclass;
    unsigned char elfdata;
    unsigned char osabi;
    unsigned char abiversion;
    uint16_t machine;
    uint64_t offset;
    uint64_t size;
};

static void die(const char *msg, const char *arg)
{
    if (arg && *arg)
        fprintf(stderr, "fatelf: %s: %s\n", msg, arg);
    else
        fprintf(stderr, "fatelf: %s\n", msg);
    exit(1);
}

static uint16_t get16(const unsigned char *p, int little)
{
    if (little)
        return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static uint32_t get32le(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t get64le(const unsigned char *p)
{
    return (uint64_t)get32le(p) | ((uint64_t)get32le(p + 4) << 32);
}

static void put16le(unsigned char *p, uint16_t v)
{
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
}

static void put32le(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

static void put64le(unsigned char *p, uint64_t v)
{
    put32le(p, (uint32_t)(v & 0xffffffffu));
    put32le(p + 4, (uint32_t)(v >> 32));
}

static int write_all(FILE *fp, const unsigned char *buf, size_t len)
{
    return fwrite(buf, 1, len, fp) == len ? 0 : -1;
}

static int write_zeros(FILE *fp, uint64_t count)
{
    unsigned char zeros[4096];
    memset(zeros, 0, sizeof(zeros));
    while (count > 0) {
        size_t n = count > sizeof(zeros) ? sizeof(zeros) : (size_t)count;
        if (write_all(fp, zeros, n) != 0)
            return -1;
        count -= n;
    }
    return 0;
}

static int copy_stream(FILE *in, FILE *out, uint64_t size)
{
    unsigned char buf[65536];
    uint64_t left = size;
    while (left > 0) {
        size_t n = left > sizeof(buf) ? sizeof(buf) : (size_t)left;
        if (fread(buf, 1, n, in) != n)
            return -1;
        if (write_all(out, buf, n) != 0)
            return -1;
        left -= n;
    }
    return 0;
}

static int read_elf_header(const char *path, struct image *img)
{
    FILE *fp;
    unsigned char eh[64];
    int little;
    off_t end;

    fp = fopen(path, "rb");
    if (!fp)
        return -1;
    if (fread(eh, 1, sizeof(eh), fp) != sizeof(eh) ||
        memcmp(eh, "\177ELF", 4) != 0) {
        fclose(fp);
        return -1;
    }
    img->elfclass = eh[4];
    img->elfdata = eh[5];
    img->osabi = eh[7];
    img->abiversion = eh[8];
    if (img->elfclass != ELFCLASS32 && img->elfclass != ELFCLASS64) {
        fclose(fp);
        return -1;
    }
    if (img->elfdata != ELFDATA2LSB && img->elfdata != ELFDATA2MSB) {
        fclose(fp);
        return -1;
    }
    little = img->elfdata == ELFDATA2LSB;
    img->machine = get16(eh + 18, little);
    if (fseeko(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return -1;
    }
    end = ftello(fp);
    if (end < 0) {
        fclose(fp);
        return -1;
    }
    img->size = (uint64_t)end;
    img->path = (char *)path;
    fclose(fp);
    return 0;
}

static unsigned char word_size_for(unsigned char elfclass)
{
    return elfclass == ELFCLASS64 ? 2u : 1u;
}

static unsigned char byte_order_for(unsigned char elfdata)
{
    return elfdata == ELFDATA2MSB ? 0u : 1u;
}

static int same_target(const struct image *a, const struct image *b)
{
    return a->elfclass == b->elfclass &&
           a->elfdata == b->elfdata &&
           a->osabi == b->osabi &&
           a->abiversion == b->abiversion &&
           a->machine == b->machine;
}

static uint64_t align_up(uint64_t value, uint64_t align)
{
    uint64_t rem = value % align;
    if (rem == 0)
        return value;
    return value + (align - rem);
}

static int cmd_glue(int argc, char **argv)
{
    const char *outpath;
    int n, i, j;
    struct image *imgs;
    uint64_t header_size, pos;
    FILE *out;
    unsigned char hdr[8];
    unsigned char rec[24];

    if (argc < 3)
        die("usage: fatelf glue OUTPUT ELF...", NULL);
    outpath = argv[1];
    n = argc - 2;
    if (n < 1 || (unsigned int)n > MAX_RECORDS)
        die("invalid number of input ELF files", NULL);

    imgs = (struct image *)calloc((size_t)n, sizeof(*imgs));
    if (!imgs)
        die("out of memory", NULL);

    for (i = 0; i < n; i++) {
        if (read_elf_header(argv[i + 2], &imgs[i]) != 0)
            die("not a valid ELF file", argv[i + 2]);
        for (j = 0; j < i; j++) {
            if (same_target(&imgs[j], &imgs[i]))
                die("duplicate ELF target", argv[i + 2]);
        }
    }

    header_size = 8u + 24u * (uint64_t)n;
    pos = header_size;
    for (i = 0; i < n; i++) {
        uint64_t off = align_up(pos, FATELF_ALIGN);
        if (off < pos || off + imgs[i].size < off)
            die("file is too large for FatELF", NULL);
        imgs[i].offset = off;
        pos = off + imgs[i].size;
    }

    out = fopen(outpath, "wb");
    if (!out)
        die("cannot create output", outpath);

    put32le(hdr, FATELF_MAGIC);
    put16le(hdr + 4, FATELF_VERSION);
    hdr[6] = (unsigned char)n;
    hdr[7] = 0;
    if (write_all(out, hdr, sizeof(hdr)) != 0)
        die("write failed", outpath);

    for (i = 0; i < n; i++) {
        put16le(rec, imgs[i].machine);
        rec[2] = imgs[i].osabi;
        rec[3] = imgs[i].abiversion;
        rec[4] = word_size_for(imgs[i].elfclass);
        rec[5] = byte_order_for(imgs[i].elfdata);
        rec[6] = 0;
        rec[7] = 0;
        put64le(rec + 8, imgs[i].offset);
        put64le(rec + 16, imgs[i].size);
        if (write_all(out, rec, sizeof(rec)) != 0)
            die("write failed", outpath);
    }

    pos = header_size;
    for (i = 0; i < n; i++) {
        FILE *in;
        if (imgs[i].offset > pos) {
            if (write_zeros(out, imgs[i].offset - pos) != 0)
                die("write failed", outpath);
            pos = imgs[i].offset;
        }
        in = fopen(imgs[i].path, "rb");
        if (!in)
            die("cannot read input", imgs[i].path);
        if (copy_stream(in, out, imgs[i].size) != 0) {
            fclose(in);
            die("copy failed", imgs[i].path);
        }
        fclose(in);
        pos += imgs[i].size;
    }

    if (fclose(out) != 0)
        die("close failed", outpath);
    if (chmod(outpath, 0755) != 0)
        die("chmod failed", outpath);
    free(imgs);
    return 0;
}

static int read_records(FILE *fp, const char *path, struct image **out_imgs,
                        unsigned int *out_n, uint64_t *out_filesize)
{
    unsigned char hdr[8];
    unsigned char rec[24];
    struct image *imgs;
    uint64_t header_size, filesize;
    off_t end;
    unsigned int n, i, j;

    if (fseeko(fp, 0, SEEK_END) != 0)
        return -1;
    end = ftello(fp);
    if (end < 8)
        return -1;
    filesize = (uint64_t)end;
    if (fseeko(fp, 0, SEEK_SET) != 0)
        return -1;
    if (fread(hdr, 1, sizeof(hdr), fp) != sizeof(hdr))
        return -1;
    if (get32le(hdr) != FATELF_MAGIC || get16(hdr + 4, 1) != FATELF_VERSION ||
        hdr[7] != 0)
        return -1;
    n = hdr[6];
    if (n == 0)
        return -1;
    header_size = 8u + 24u * (uint64_t)n;
    if (header_size > filesize)
        return -1;

    imgs = (struct image *)calloc(n, sizeof(*imgs));
    if (!imgs)
        die("out of memory", NULL);
    for (i = 0; i < n; i++) {
        unsigned char word_size, byte_order;
        if (fread(rec, 1, sizeof(rec), fp) != sizeof(rec)) {
            free(imgs);
            return -1;
        }
        imgs[i].machine = get16(rec, 1);
        imgs[i].osabi = rec[2];
        imgs[i].abiversion = rec[3];
        word_size = rec[4];
        byte_order = rec[5];
        if ((word_size != 1 && word_size != 2) ||
            byte_order > 1 || rec[6] != 0 || rec[7] != 0) {
            free(imgs);
            return -1;
        }
        imgs[i].elfclass = word_size == 2 ? ELFCLASS64 : ELFCLASS32;
        imgs[i].elfdata = byte_order == 0 ? ELFDATA2MSB : ELFDATA2LSB;
        imgs[i].offset = get64le(rec + 8);
        imgs[i].size = get64le(rec + 16);
        if (imgs[i].size == 0 || imgs[i].offset < header_size ||
            imgs[i].offset > filesize ||
            imgs[i].size > filesize - imgs[i].offset ||
            imgs[i].offset % FATELF_ALIGN != 0) {
            free(imgs);
            return -1;
        }
        for (j = 0; j < i; j++) {
            uint64_t a0 = imgs[j].offset, a1 = a0 + imgs[j].size;
            uint64_t b0 = imgs[i].offset, b1 = b0 + imgs[i].size;
            if (b0 < a1 && a0 < b1) {
                free(imgs);
                return -1;
            }
            if (same_target(&imgs[j], &imgs[i])) {
                free(imgs);
                return -1;
            }
        }
    }
    (void)path;
    *out_imgs = imgs;
    *out_n = n;
    *out_filesize = filesize;
    return 0;
}

static int verify_payload(FILE *fp, const struct image *img)
{
    unsigned char eh[64];
    unsigned char elfclass, elfdata;
    uint16_t machine;
    int little;

    if (fseeko(fp, (off_t)img->offset, SEEK_SET) != 0)
        return -1;
    if (fread(eh, 1, sizeof(eh), fp) != sizeof(eh))
        return -1;
    if (memcmp(eh, "\177ELF", 4) != 0)
        return -1;
    elfclass = eh[4];
    elfdata = eh[5];
    if (elfclass != img->elfclass || elfdata != img->elfdata ||
        eh[7] != img->osabi || eh[8] != img->abiversion)
        return -1;
    little = elfdata == ELFDATA2LSB;
    machine = get16(eh + 18, little);
    return machine == img->machine ? 0 : -1;
}

static int cmd_verify(int argc, char **argv)
{
    FILE *fp;
    struct image *imgs = NULL;
    unsigned int n = 0, i;
    uint64_t filesize = 0;

    if (argc != 2)
        die("usage: fatelf verify FILE", NULL);
    fp = fopen(argv[1], "rb");
    if (!fp)
        die("cannot open", argv[1]);
    if (read_records(fp, argv[1], &imgs, &n, &filesize) != 0) {
        fclose(fp);
        die("invalid FatELF file", argv[1]);
    }
    for (i = 0; i < n; i++) {
        if (verify_payload(fp, &imgs[i]) != 0) {
            fclose(fp);
            free(imgs);
            die("ELF payload does not match record", argv[1]);
        }
    }
    printf("fatelf: ok, %u records in %" PRIu64 " bytes\n", n, filesize);
    for (i = 0; i < n; i++) {
        printf("  record %u: ELF%u machine=%u offset=%" PRIu64
               " size=%" PRIu64 "\n",
               i, imgs[i].elfclass == ELFCLASS64 ? 64u : 32u,
               (unsigned)imgs[i].machine, imgs[i].offset, imgs[i].size);
    }
    fclose(fp);
    free(imgs);
    return 0;
}

static int cmd_extract(int argc, char **argv)
{
    FILE *fp;
    FILE *out;
    struct image *imgs = NULL;
    unsigned int n = 0, i;
    uint64_t filesize = 0;
    unsigned char want;
    int found = 0;

    if (argc != 4)
        die("usage: fatelf extract FILE 64|32 OUTPUT", NULL);
    if (strcmp(argv[2], "64") == 0)
        want = ELFCLASS64;
    else if (strcmp(argv[2], "32") == 0)
        want = ELFCLASS32;
    else
        die("class must be 64 or 32", argv[2]);

    fp = fopen(argv[1], "rb");
    if (!fp)
        die("cannot open", argv[1]);
    if (read_records(fp, argv[1], &imgs, &n, &filesize) != 0) {
        fclose(fp);
        die("invalid FatELF file", argv[1]);
    }
    for (i = 0; i < n; i++) {
        if (imgs[i].elfclass == want) {
            found = 1;
            break;
        }
    }
    if (!found) {
        fclose(fp);
        free(imgs);
        die("no matching ELF class in file", argv[1]);
    }
    if (verify_payload(fp, &imgs[i]) != 0) {
        fclose(fp);
        free(imgs);
        die("ELF payload does not match record", argv[1]);
    }
    if (fseeko(fp, (off_t)imgs[i].offset, SEEK_SET) != 0) {
        fclose(fp);
        free(imgs);
        die("seek failed", argv[1]);
    }
    out = fopen(argv[3], "wb");
    if (!out) {
        fclose(fp);
        free(imgs);
        die("cannot create output", argv[3]);
    }
    if (copy_stream(fp, out, imgs[i].size) != 0 ||
        fclose(out) != 0) {
        fclose(fp);
        free(imgs);
        die("extract failed", argv[3]);
    }
    if (chmod(argv[3], 0755) != 0) {
        fclose(fp);
        free(imgs);
        die("chmod failed", argv[3]);
    }
    fclose(fp);
    free(imgs);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr,
                "usage: fatelf glue OUTPUT ELF...\n"
                "       fatelf verify FILE\n"
                "       fatelf extract FILE 64|32 OUTPUT\n");
        return 2;
    }
    if (strcmp(argv[1], "glue") == 0)
        return cmd_glue(argc - 1, argv + 1);
    if (strcmp(argv[1], "verify") == 0)
        return cmd_verify(argc - 1, argv + 1);
    if (strcmp(argv[1], "extract") == 0)
        return cmd_extract(argc - 1, argv + 1);
    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        fprintf(stderr,
                "usage: fatelf glue OUTPUT ELF...\n"
                "       fatelf verify FILE\n"
                "       fatelf extract FILE 64|32 OUTPUT\n");
        return 0;
    }
    fprintf(stderr, "fatelf: unknown command: %s\n", argv[1]);
    return 2;
}
