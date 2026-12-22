#!/bin/sh
# Build a separate 32-bit package tree in build32/.
# Usage: sh ./build-32.sh [--profile=gnu|bsd|posix] [--out=DIR]
set -eu

ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)
PROFILE=posix
OUT=build32

# POSIX-only profile: the 66 POSIX.1-2024 utilities (plus the [ alias).
POSIX_UTILS="basename cat chgrp chmod chown cksum cmp comm cp csplit cut date dd df dirname du echo env expand expr false fold head id join kill link ln logname ls mkdir mkfifo mv nice nl nohup od paste pathchk pr printf pwd readlink realpath rm rmdir sleep sort split stty sync tail tee test timeout touch tr true tsort tty uname unexpand uniq unlink wc who"

while [ $# -gt 0 ]; do
    case "$1" in
    --profile=*) PROFILE=${1#*=}; shift ;;
    --profile)
        if [ $# -lt 2 ]; then             echo "build-32: --profile requires gnu, bsd, or posix" >&2; exit 2; fi
        PROFILE=$2; shift 2 ;;
    --out=*) OUT=${1#*=}; shift ;;
    --out)
        if [ $# -lt 2 ]; then echo "build-32: --out requires a directory" >&2; exit 2; fi
        OUT=$2; shift 2 ;;
    --help|-h)
        echo "usage: sh ./build-32.sh [--profile=gnu|bsd|posix] [--out=DIR]"
        exit 0 ;;
    *)
        echo "build-32: unknown argument: $1" >&2
        exit 2 ;;
    esac
done
case "$PROFILE" in gnu|bsd|posix) ;; *) echo "build-32: unknown profile: $PROFILE" >&2; exit 2 ;; esac

cd "$ROOT" || exit 1
if [ -n "${CC32:-}" ]; then
    :
elif [ -x "$ROOT/.toolchains/i686-musl-gcc" ]; then
    CC32="$ROOT/.toolchains/i686-musl-gcc"
else
    CC32="${CC:-cc} -m32"
fi
case "$OUT" in
    /*) BUILD=$OUT ;;
    *) BUILD="$ROOT/$OUT" ;;
esac
TMP=${TMPDIR:-/tmp}/ufo-cu-32check.$$
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
mkdir -p "$TMP"

cat > "$TMP/probe.c" <<'EOF'
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
int main(void)
{
    if (sizeof(void *) != 4) return 1;
    printf("%zu %zu %zu\n", sizeof(long), sizeof(off_t), sizeof(time_t));
    return 0;
}
EOF

if ! $CC32 -std=c17 "$TMP/probe.c" -o "$TMP/probe" >"$TMP/probe.log" 2>&1; then
    echo "build-32: 32-bit compiler or C library is not available." >&2
    echo "build-32: install gcc-multilib and libc6-dev-i386 for glibc, or a 32-bit musl toolchain." >&2
    sed -n '1,3p' "$TMP/probe.log" >&2 || true
    exit 1
fi
if ! "$TMP/probe" >/dev/null 2>&1; then
    echo "build-32: this machine cannot run 32-bit executables." >&2
    exit 1
fi

mkdir -p "$BUILD"
CONFIG_OUT="$OUT/config.mk" CC="$CC32" sh "$ROOT/configure" --profile="$PROFILE"

(
    cd "$ROOT"
    case "$OUT" in
        /*) CONF="$OUT/config.mk" ;;
        *) CONF="./$OUT/config.mk" ;;
    esac
    # shellcheck disable=SC1090
    . "$CONF"
    : "${CC:=cc}" "${POSIX_LEVEL:=200809L}" "${XOPEN:=}" "${LFS:=}" "${FEATURES:=}" "${PROFILE:=posix}"
    case "$PROFILE" in
        gnu) PROFILE_DEF=-DCU_PROFILE_GNU=1 ;;
        bsd) PROFILE_DEF=-DCU_PROFILE_BSD=1 ;;
        posix) PROFILE_DEF=-DCU_PROFILE_POSIX=1 ;;
        *) echo "build-32: unknown profile: $PROFILE" >&2; exit 2 ;;
    esac
    XOPEN_DEF=
    if [ -n "$XOPEN" ]; then XOPEN_DEF="-D_XOPEN_SOURCE=$XOPEN"; fi
    CFLAGS=${CFLAGS:-"-O2 -g"}
    SAN_DEF=
    case "$CFLAGS" in
        *-fsanitize=*address*) SAN_DEF=-DCU_ASAN_PRELOAD=1 ;;
    esac
    BASE="-std=c17 -D_POSIX_C_SOURCE=$POSIX_LEVEL $XOPEN_DEF $LFS $FEATURES $PROFILE_DEF -Iinclude $CFLAGS $SAN_DEF -Wall -Wextra -Wpedantic"
    if [ "${WERROR:-0}" = 1 ]; then BASE="$BASE -Werror"; fi

    rm -rf "$OUT/obj" "$OUT/bin" "$OUT/libcu.a"
    mkdir -p "$OUT/obj" "$OUT/bin"

    for f in lib/*.c; do
        name=${f##*/}; name=${name%.c}
        $CC $BASE -c "$f" -o "$OUT/obj/lib_$name.o"
    done
    ar rcs "$OUT/libcu.a" "$OUT"/obj/lib_*.o

    if [ "$PROFILE" != posix ] && [ -f preload/stdbuf_preload.c ]; then
        PRELOAD_CFLAGS=
        for f in $CFLAGS; do
            case "$f" in
                -fsanitize=*) ;;
                *) PRELOAD_CFLAGS="$PRELOAD_CFLAGS $f" ;;
            esac
        done
        if $CC -std=c17 $PRELOAD_CFLAGS -fPIC -shared preload/stdbuf_preload.c \
              -o "$OUT/bin/libstdbuf.so" 2>/dev/null; then
            :
        else
            rm -f "$OUT/bin/libstdbuf.so"
        fi
    fi

    for f in src/*.c; do
        name=${f##*/}; name=${name%.c}
        if [ "$PROFILE" = posix ]; then
            case " $POSIX_UTILS " in
                *" $name "*) ;;
                *) continue ;;
            esac
        fi
        $CC $BASE -c "$f" -o "$OUT/obj/util_$name.o"
        $CC $BASE "$OUT/obj/util_$name.o" "$OUT/libcu.a" -o "$OUT/bin/$name"
    done
    if [ -x "$OUT/bin/test" ]; then cp "$OUT/bin/test" "$OUT/bin/["; fi
)

# Verify that every artifact is ELF class 32.
if command -v file >/dev/null 2>&1; then
    for f in "$BUILD"/bin/*; do
        case "$(file -b "$f" 2>/dev/null)" in
            *ELF*32-bit*) ;;
            *) echo "build-32: not ELF class 32: $f" >&2; exit 1 ;;
        esac
    done
elif command -v readelf >/dev/null 2>&1; then
    for f in "$BUILD"/bin/*; do
        readelf -h "$f" 2>/dev/null | grep -q 'Class:.*ELF32' || {
            echo "build-32: not ELF class 32: $f" >&2; exit 1;
        }
    done
else
    echo "build-32: need file or readelf to verify ELF class 32" >&2
    exit 1
fi
{
    echo "ABI=ELF32"
    echo "PROFILE=$PROFILE"
    echo "CC=$CC32"
} > "$BUILD/ELF32"
echo "Built $(ls "$BUILD/bin" | wc -l | tr -d ' ') commands in $OUT/bin (ELF32, profile $PROFILE)"
