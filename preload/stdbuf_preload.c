#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void apply(const char *env, FILE *stream)
{
    const char *v = getenv(env);
    if (!v || !*v) return;
    if (strcmp(v, "L") == 0) {
        setvbuf(stream, NULL, _IOLBF, 0);
    } else if (strcmp(v, "0") == 0) {
        setvbuf(stream, NULL, _IONBF, 0);
    } else {
        char *end;
        unsigned long n = strtoul(v, &end, 10);
        if (*end == '\0' && n > 0) {
            char *buf = malloc((size_t)n);
            if (buf) setvbuf(stream, buf, _IOFBF, (size_t)n);
        }
    }
}

__attribute__((constructor))
static void stdbuf_init(void)
{
    apply("_STDBUF_I", stdin);
    apply("_STDBUF_O", stdout);
    apply("_STDBUF_E", stderr);
}
