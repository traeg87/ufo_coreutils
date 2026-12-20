#!/bin/sh
# Portable build script for ufo_coreutils. Uses only POSIX sh and tools.
set -eu

if [ -f config.mk ]; then
    . ./config.mk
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
BASE="-std=c17 -D_POSIX_C_SOURCE=$POSIX_LEVEL $XOPEN_DEF $LFS $FEATURES -Iinclude $CFLAGS -Wall -Wextra -Wpedantic"
if [ "${WERROR:-0}" = 1 ]; then
    BASE="$BASE -Werror"
fi

rm -rf build/obj build/bin build/libcu.a
mkdir -p build/obj build/bin

# Shared library.
for f in lib/*.c; do
    name=${f##*/}; name=${name%.c}
    $CC $BASE -c "$f" -o "build/obj/lib_$name.o"
done
ar rcs build/libcu.a build/obj/lib_*.o

# One executable per src/<name>.c.
for f in src/*.c; do
    name=${f##*/}; name=${name%.c}
    $CC $BASE -c "$f" -o "build/obj/util_$name.o"
    $CC $BASE "build/obj/util_$name.o" build/libcu.a -o "build/bin/$name"
done

# test and [ are the same program.
if [ -x build/bin/test ]; then
    cp build/bin/test "build/bin/["
fi

echo "Built $(ls build/bin | wc -l | tr -d ' ') commands in build/bin"
