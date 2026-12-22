#!/bin/sh
# Portable build script for ufo_coreutils. Uses only POSIX sh and tools.
# Usage: sh ./build.sh [--format=elf64|elf32|fatelf] [--profile=gnu|bsd|posix]
#                     [--out=DIR] [--config=FILE]
set -eu

ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)

# POSIX-only profile: the 66 POSIX.1-2024 utilities (plus the [ alias).
POSIX_UTILS="basename cat chgrp chmod chown cksum cmp comm cp csplit cut date dd df dirname du echo env expand expr false fold head id join kill link ln logname ls mkdir mkfifo mv nice nl nohup od paste pathchk pr printf pwd readlink realpath rm rmdir sleep sort split stty sync tail tee test timeout touch tr true tsort tty uname unexpand uniq unlink wc who"

FORMAT=elf64
CLI_PROFILE=
OUT=build
OUT_SET=0
CONFIG=${CU_CONFIG:-config.mk}
CONFIG_SET=0

while [ $# -gt 0 ]; do
    case "$1" in
    --format=*) FORMAT=${1#*=}; shift ;;
    --format)
        if [ $# -lt 2 ]; then
            echo "build.sh: --format requires elf64, elf32, or fatelf" >&2
            exit 2
        fi
        FORMAT=$2; shift 2 ;;
    --profile=*) CLI_PROFILE=${1#*=}; shift ;;
    --profile)
        if [ $# -lt 2 ]; then             echo "build.sh: --profile requires gnu, bsd, or posix" >&2; exit 2; fi
        CLI_PROFILE=$2; shift 2 ;;
    --out=*) OUT=${1#*=}; OUT_SET=1; shift ;;
    --out)
        if [ $# -lt 2 ]; then echo "build.sh: --out requires a directory" >&2; exit 2; fi
        OUT=$2; OUT_SET=1; shift 2 ;;
    --config=*) CONFIG=${1#*=}; CONFIG_SET=1; shift ;;
    --config)
        if [ $# -lt 2 ]; then echo "build.sh: --config requires a file name" >&2; exit 2; fi
        CONFIG=$2; CONFIG_SET=1; shift 2 ;;
    --help|-h)
        echo "usage: sh ./build.sh [--format=elf64|elf32|fatelf] [--profile=gnu|bsd|posix] [--out=DIR] [--config=FILE]"
        exit 0 ;;
    *)
        echo "build.sh: unknown argument: $1" >&2
        exit 2 ;;
    esac
done

case "$FORMAT" in
    64|elf64) FORMAT=elf64 ;;
    32|elf32) FORMAT=elf32 ;;
    fat|fatelf) FORMAT=fatelf ;;
    *) echo "build.sh: unknown format: $FORMAT (use elf64, elf32, or fatelf)" >&2; exit 2 ;;
esac

if [ "$FORMAT" = elf32 ]; then
    if [ "$OUT_SET" = 1 ] && [ -n "$CLI_PROFILE" ]; then
        exec sh "$ROOT/build-32.sh" --profile="$CLI_PROFILE" --out="$OUT"
    elif [ "$OUT_SET" = 1 ]; then
        exec sh "$ROOT/build-32.sh" --out="$OUT"
    elif [ -n "$CLI_PROFILE" ]; then
        exec sh "$ROOT/build-32.sh" --profile="$CLI_PROFILE"
    else
        exec sh "$ROOT/build-32.sh"
    fi
fi

if [ "$FORMAT" = fatelf ]; then
    if [ "$CONFIG_SET" = 1 ]; then
        echo "build.sh: --config is not used with --format=fatelf" >&2
        exit 2
    fi
    if [ "$OUT_SET" = 1 ] && [ -n "$CLI_PROFILE" ]; then
        exec sh "$ROOT/build-fat.sh" --profile="$CLI_PROFILE" --out="$OUT"
    elif [ "$OUT_SET" = 1 ]; then
        exec sh "$ROOT/build-fat.sh" --out="$OUT"
    elif [ -n "$CLI_PROFILE" ]; then
        exec sh "$ROOT/build-fat.sh" --profile="$CLI_PROFILE"
    else
        exec sh "$ROOT/build-fat.sh"
    fi
fi

cd "$ROOT" || exit 1
case "$CONFIG" in
    /*|*/*) ;;
    *) CONFIG="./$CONFIG" ;;
esac
if [ -f "$CONFIG" ]; then
    # shellcheck disable=SC1090
    . "$CONFIG"
elif [ "$CONFIG_SET" = 1 ]; then
    echo "build.sh: config file not found: $CONFIG" >&2
    exit 2
else
    CC=${CC:-cc}
    POSIX_LEVEL=200809L
    XOPEN=700
    LFS=-D_FILE_OFFSET_BITS=64
    FEATURES=
    PROFILE=posix
fi

: "${CC:=cc}" "${POSIX_LEVEL:=200809L}" "${XOPEN:=}" "${LFS:=}" "${FEATURES:=}" "${PROFILE:=posix}"
if [ -n "$CLI_PROFILE" ]; then
    PROFILE=$CLI_PROFILE
fi
case "$PROFILE" in
    gnu) PROFILE_DEF=-DCU_PROFILE_GNU=1 ;;
    bsd) PROFILE_DEF=-DCU_PROFILE_BSD=1 ;;
    posix) PROFILE_DEF=-DCU_PROFILE_POSIX=1 ;;
    *) echo "build.sh: unknown profile: $PROFILE" >&2; exit 2 ;;
esac

XOPEN_DEF=
if [ -n "$XOPEN" ]; then
    XOPEN_DEF="-D_XOPEN_SOURCE=$XOPEN"
fi

CFLAGS=${CFLAGS:-"-O2 -g"}
SAN_DEF=
case "$CFLAGS" in
    *-fsanitize=*address*) SAN_DEF=-DCU_ASAN_PRELOAD=1 ;;
esac
BASE="-std=c17 -D_POSIX_C_SOURCE=$POSIX_LEVEL $XOPEN_DEF $LFS $FEATURES $PROFILE_DEF -Iinclude $CFLAGS $SAN_DEF -Wall -Wextra -Wpedantic"
if [ "${WERROR:-0}" = 1 ]; then
    BASE="$BASE -Werror"
fi

rm -rf "$OUT/obj" "$OUT/bin" "$OUT/libcu.a"
mkdir -p "$OUT/obj" "$OUT/bin"

# Shared library.
for f in lib/*.c; do
    name=${f##*/}; name=${name%.c}
    $CC $BASE -c "$f" -o "$OUT/obj/lib_$name.o"
done
ar rcs "$OUT/libcu.a" "$OUT"/obj/lib_*.o

# Optional preload library for stdbuf (skip cleanly when the compiler has no
# shared-library support).
if [ "$PROFILE" != posix ] && [ -f preload/stdbuf_preload.c ]; then
    PRELOAD_CFLAGS=
    for f in $CFLAGS; do
        case "$f" in
            -fsanitize=*) ;;
            *) PRELOAD_CFLAGS="$PRELOAD_CFLAGS $f" ;;
        esac
    done
    if $CC -std=c17 $PRELOAD_CFLAGS -fPIC -shared preload/stdbuf_preload.c -o "$OUT/libstdbuf.so" 2>/dev/null; then
        :
    else
        rm -f "$OUT/libstdbuf.so"
    fi
fi

# One executable per src/<name>.c.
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

# test and [ are the same program.
if [ -x "$OUT/bin/test" ]; then
    cp "$OUT/bin/test" "$OUT/bin/["
fi

echo "Built $(ls "$OUT/bin" | wc -l | tr -d ' ') commands in $OUT/bin"
