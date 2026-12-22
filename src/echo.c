#include "cu.h"

#include <errno.h>
#include <string.h>

static int status;

static void out_char(int c)
{
    if (c == EOF || putchar(c) == EOF) status = 1;
}

/* Write one operand, interpreting the XSI escape sequences.  Returns 1 when
 * \c was seen (stop all further output). */
static int write_operand(const char *s)
{
    const char *p = s;
    while (*p) {
        if (*p != '\\') {
            out_char((unsigned char)*p++);
            continue;
        }
        p++;
        switch (*p) {
        case 'a': out_char('\a'); p++; break;
        case 'b': out_char('\b'); p++; break;
        case 'c': return 1;
        case 'f': out_char('\f'); p++; break;
        case 'n': out_char('\n'); p++; break;
        case 'r': out_char('\r'); p++; break;
        case 't': out_char('\t'); p++; break;
        case 'v': out_char('\v'); p++; break;
        case '\\': out_char('\\'); p++; break;
        case '0': {
            int v = 0, k = 0;
            p++;
            while (k < 3 && *p >= '0' && *p <= '7') {
                v = v * 8 + (*p - '0');
                p++;
                k++;
            }
            out_char(v & 0xff);
            break;
        }
        default:
            if (*p == '\0') {
                out_char('\\');
            } else {
                out_char('\\');
                out_char((unsigned char)*p++);
            }
            break;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int newline = 1;
    int i = 1;
    int stop = 0;

    cu_init(argv[0]);
    if (argc > 1 && strcmp(argv[1], "-n") == 0) {
        newline = 0;
        i = 2;
    }
    for (; i < argc && !stop; i++) {
        if (i > (newline ? 1 : 2)) out_char(' ');
        if (write_operand(argv[i])) stop = 1;
    }
    if (newline && !stop) out_char('\n');
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
