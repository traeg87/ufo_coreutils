#include "cu.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

void cu_mode_string(mode_t m, char out[11])
{
    char type = '-';
    if (S_ISDIR(m)) type = 'd';
    else if (S_ISLNK(m)) type = 'l';
    else if (S_ISCHR(m)) type = 'c';
    else if (S_ISBLK(m)) type = 'b';
    else if (S_ISFIFO(m)) type = 'p';
    else if (S_ISSOCK(m)) type = 's';
    out[0] = type;
    out[1] = (m & S_IRUSR) ? 'r' : '-';
    out[2] = (m & S_IWUSR) ? 'w' : '-';
    if (m & S_ISUID) out[3] = (m & S_IXUSR) ? 's' : 'S';
    else out[3] = (m & S_IXUSR) ? 'x' : '-';
    out[4] = (m & S_IRGRP) ? 'r' : '-';
    out[5] = (m & S_IWGRP) ? 'w' : '-';
    if (m & S_ISGID) out[6] = (m & S_IXGRP) ? 's' : 'S';
    else out[6] = (m & S_IXGRP) ? 'x' : '-';
    out[7] = (m & S_IROTH) ? 'r' : '-';
    out[8] = (m & S_IWOTH) ? 'w' : '-';
    if (m & 01000) out[9] = (m & S_IXOTH) ? 't' : 'T';
    else out[9] = (m & S_IXOTH) ? 'x' : '-';
    out[10] = '\0';
}

static int parse_octal(const char *s, mode_t *out)
{
    mode_t v = 0;
    int digits = 0;
    const char *p = s;
    while (*p >= '0' && *p <= '7') {
        v = (v << 3) | (mode_t)(*p - '0');
        p++;
        digits++;
    }
    if (*p != '\0' || digits == 0 || digits > 4) return -1;
    *out = v & 07777;
    return 0;
}

/* Apply one symbolic clause to cur. */
static int apply_clause(const char *cl, size_t len, mode_t cur, mode_t umask,
                        int is_dir, mode_t *out_spec)
{
    size_t i = 0;
    unsigned who = 0; /* bit0=u, bit1=g, bit2=o */
    int who_given = 0;
    mode_t rwx_mask = 0;
    mode_t bits = 0;
    char op;
    int saw_perm = 0;

    while (i < len && (cl[i] == 'u' || cl[i] == 'g' || cl[i] == 'o' || cl[i] == 'a')) {
        who_given = 1;
        if (cl[i] == 'u' || cl[i] == 'a') who |= 1u;
        if (cl[i] == 'g' || cl[i] == 'a') who |= 2u;
        if (cl[i] == 'o' || cl[i] == 'a') who |= 4u;
        i++;
    }
    if (i >= len || (cl[i] != '+' && cl[i] != '-' && cl[i] != '=')) return -1;
    op = cl[i++];
    if (!who_given) who = 7u;
    for (; i < len; i++) {
        char c = cl[i];
        if (c == 'r') {
            if (who & 1) bits |= S_IRUSR;
            if (who & 2) bits |= S_IRGRP;
            if (who & 4) bits |= S_IROTH;
            saw_perm = 1;
        } else if (c == 'w') {
            if (who & 1) bits |= S_IWUSR;
            if (who & 2) bits |= S_IWGRP;
            if (who & 4) bits |= S_IWOTH;
            saw_perm = 1;
        } else if (c == 'x') {
            if (who & 1) bits |= S_IXUSR;
            if (who & 2) bits |= S_IXGRP;
            if (who & 4) bits |= S_IXOTH;
            saw_perm = 1;
        } else if (c == 'X') {
            if (is_dir || (cur & 0111)) {
                if (who & 1) bits |= S_IXUSR;
                if (who & 2) bits |= S_IXGRP;
                if (who & 4) bits |= S_IXOTH;
            }
            saw_perm = 1;
        } else if (c == 's') {
            if (who & 1) bits |= S_ISUID;
            if (who & 2) bits |= S_ISGID;
            saw_perm = 1;
        } else if (c == 't') {
            bits |= 01000;
            saw_perm = 1;
        } else if (c == 'u' || c == 'g' || c == 'o') {
            mode_t src = 0;
            if (c == 'u') src = (cur >> 6) & 7;
            else if (c == 'g') src = (cur >> 3) & 7;
            else src = cur & 7;
            if (who & 1) bits |= src << 6;
            if (who & 2) bits |= src << 3;
            if (who & 4) bits |= src;
            saw_perm = 1;
        } else {
            return -1;
        }
    }
    (void)saw_perm;

    if (who & 1) rwx_mask |= S_IRWXU | S_ISUID;
    if (who & 2) rwx_mask |= S_IRWXG | S_ISGID;
    if (who & 4) rwx_mask |= S_IRWXO | 01000;

    /* With no explicit "who", bits masked by umask are not changed. */
    if (!who_given) rwx_mask &= ~umask;

    if (op == '=') cur = (cur & ~rwx_mask) | (bits & rwx_mask);
    else if (op == '+') cur |= (bits & rwx_mask);
    else cur &= ~(bits & rwx_mask);
    *out_spec = cur;
    return 0;
}

int cu_parse_mode(const char *spec, mode_t base, mode_t umask, mode_t *out)
{
    mode_t cur = base & 07777;
    const char *p;

    if (!spec || !*spec) return -1;
    if (spec[0] >= '0' && spec[0] <= '7') {
        mode_t m;
        if (parse_octal(spec, &m) < 0) return -1;
        *out = m;
        return 0;
    }
    p = spec;
    while (*p) {
        const char *start = p;
        mode_t next;
        while (*p && *p != ',') p++;
        if (p == start) return -1;
        if (apply_clause(start, (size_t)(p - start), cur, umask, S_ISDIR(base), &next) < 0) return -1;
        cur = next;
        if (*p == ',') {
            p++;
            if (!*p) return -1;
        }
    }
    *out = cur;
    return 0;
}
