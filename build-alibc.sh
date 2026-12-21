#!/bin/sh
# Build ufo_coreutils with the alibc library (default: ../lib-c).
# Usage: sh ./build-alibc.sh
#        ALIBC_DIR=/path/to/lib-c sh ./build-alibc.sh
set -eu

ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)
ALIBC_DIR=${ALIBC_DIR:-"$ROOT/../lib-c"}
ALIBC_DIR=$(CDPATH= cd "$ALIBC_DIR" 2>/dev/null && pwd) || {
    echo "build-alibc: cannot find ALIBC_DIR" >&2
    exit 1
}
if [ ! -f "$ALIBC_DIR/include/alibc/stdio.h" ]; then
    echo "build-alibc: $ALIBC_DIR does not look like lib-c" >&2
    exit 1
fi

if [ ! -f "$ALIBC_DIR/build/libalibc.a" ]; then
    echo "build-alibc: building alibc in $ALIBC_DIR" >&2
    make -C "$ALIBC_DIR" >/dev/null || exit 1
fi

if [ -f "$ROOT/config.mk" ]; then
    . "$ROOT/config.mk"
else
    CC=${CC:-cc}
    POSIX_LEVEL=200809L
    XOPEN=700
    LFS=-D_FILE_OFFSET_BITS=64
    FEATURES=
fi

: "${CC:=cc}" "${POSIX_LEVEL:=200809L}" "${XOPEN:=}" "${LFS:=}" "${FEATURES:=}"

XOPEN_DEF=
if [ -n "$XOPEN" ]; then
    XOPEN_DEF="-D_XOPEN_SOURCE=$XOPEN"
fi

CFLAGS=${CFLAGS:-"-O2 -g"}
BASE="-std=c17 -D_POSIX_C_SOURCE=$POSIX_LEVEL $XOPEN_DEF $LFS $FEATURES -I$ROOT/include -I$ALIBC_DIR/include $CFLAGS -Wall -Wextra -Wpedantic"
if [ "${WERROR:-0}" = 1 ]; then
    BASE="$BASE -Werror"
fi
COMPAT="-include $ROOT/compat/alibc_compat.h"

cd "$ROOT"
rm -rf build/obj build/bin build/libcu.a
mkdir -p build/obj build/bin

$CC $BASE -c compat/alibc_compat.c -o build/obj/compat_alibc.o

for f in lib/*.c; do
    name=${f##*/}; name=${name%.c}
    $CC $BASE $COMPAT -c "$f" -o "build/obj/lib_$name.o"
done
ar rcs build/libcu.a build/obj/lib_*.o

for f in src/*.c; do
    name=${f##*/}; name=${name%.c}
    $CC $BASE $COMPAT -c "$f" -o "build/obj/util_$name.o"
    $CC $BASE "build/obj/util_$name.o" build/obj/compat_alibc.o \
        build/libcu.a "$ALIBC_DIR/build/libalibc.a" -pthread -lm \
        -o "build/bin/$name"
done

if [ -x build/bin/test ]; then
    cp build/bin/test "build/bin/["
fi

echo "Built $(ls build/bin | wc -l | tr -d ' ') commands with alibc in build/bin"
