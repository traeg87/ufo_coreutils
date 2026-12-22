#include "cu.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifndef CU_HAVE_UTMPX
#define CU_HAVE_UTMPX 0
#endif
#if CU_HAVE_UTMPX
#include <utmpx.h>
#else
#include <utmp.h>
#endif
#ifndef CU_HAVE_UTMPXNAME
#define CU_HAVE_UTMPXNAME 0
#endif
#if CU_HAVE_UTMPXNAME
extern int utmpxname(const char *);
#endif

static int first = 1;

static void emit_name(const char *s, size_t n)
{
    size_t i, len = 0;
    while (len < n && s[len]) len++;
    if (len == 0) return;
    if (!first) putchar(' ');
    fwrite(s, 1, len, stdout);
    first = 0;
    (void)i;
}

int main(int argc, char **argv)
{
    int status = 0;

    cu_init(argv[0]);
    if (argc > 2) {
        cu_error(2, 0, "usage: users [file]");
        return 2;
    }
#if CU_HAVE_UTMPX
    if (argc == 2) {
#if CU_HAVE_UTMPXNAME
        {
            FILE *chk = fopen(argv[1], "r");
            if (!chk) {
                cu_error(0, errno, "%s", argv[1]);
                return 1;
            }
            fclose(chk);
        }
        if (utmpxname(argv[1]) != 0) {
            cu_error(0, errno, "%s", argv[1]);
            return 1;
        }
#else
        cu_error(0, 0, "alternate utmp file not supported");
        return 1;
#endif
    }
    setutxent();
    {
        struct utmpx *u;
        while ((u = getutxent()) != NULL) {
            if (u->ut_type != USER_PROCESS) continue;
            emit_name(u->ut_user, sizeof u->ut_user);
        }
    }
    endutxent();
#else
    {
        const char *path = argc == 2 ? argv[1] : "/var/run/utmp";
        FILE *fp = fopen(path, "r");
        struct utmp u;
        if (!fp) {
            cu_error(0, errno, "%s", path);
            return 1;
        }
        while (fread(&u, sizeof u, 1, fp) == 1)
            emit_name(u.ut_name, sizeof u.ut_name);
        fclose(fp);
    }
#endif
    if (!first) putchar('\n');
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(0, errno, "write error");
        status = 1;
    }
    return status;
}
