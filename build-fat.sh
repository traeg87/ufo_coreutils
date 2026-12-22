#!/bin/sh
# Build FatELF (64/32) binaries in a separate tree in build-fat/.
# Usage: sh ./build-fat.sh [--profile=gnu|bsd|posix] [--out=DIR]
set -eu

ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)
PROFILE=posix
OUT=build-fat

while [ $# -gt 0 ]; do
    case "$1" in
    --profile=*) PROFILE=${1#*=}; shift ;;
    --profile)
        if [ $# -lt 2 ]; then echo "build-fat: --profile requires gnu, bsd, or posix" >&2; exit 2; fi
        PROFILE=$2; shift 2 ;;
    --out=*) OUT=${1#*=}; shift ;;
    --out)
        if [ $# -lt 2 ]; then echo "build-fat: --out requires a directory" >&2; exit 2; fi
        OUT=$2; shift 2 ;;
    --help|-h)
        echo "usage: sh ./build-fat.sh [--profile=gnu|bsd|posix] [--out=DIR]"
        exit 0 ;;
    *)
        echo "build-fat: unknown argument: $1" >&2
        exit 2 ;;
    esac
done
case "$PROFILE" in gnu|bsd|posix) ;; *) echo "build-fat: unknown profile: $PROFILE" >&2; exit 2 ;; esac

cd "$ROOT" || exit 1
case "$OUT" in
    /*) BUILD=$OUT ;;
    *) BUILD="$ROOT/$OUT" ;;
esac

if [ -n "${CC64:-}" ]; then
    CC64=$CC64
elif [ -n "${CC:-}" ]; then
    CC64=$CC
else
    CC64=cc
fi

TOOL="$BUILD/fatelf"
WORK64="$BUILD/elf64"
WORK32="$BUILD/elf32"

rm -rf "$BUILD/bin" "$WORK64" "$WORK32" "$TOOL" "$BUILD/FATELF"
mkdir -p "$BUILD" "$WORK64" "$WORK32"

# Build the 64-bit ELF tree with the host compiler.
if ! CONFIG_OUT="$WORK64/config.mk" CC="$CC64" sh "$ROOT/configure" \
        --profile="$PROFILE" >"$BUILD/configure64.log" 2>&1; then
    echo "build-fat: 64-bit configure failed" >&2
    tail -20 "$BUILD/configure64.log" >&2
    exit 1
fi
if ! CU_CONFIG="$WORK64/config.mk" sh "$ROOT/build.sh" --out="$WORK64" \
        >"$BUILD/build64.log" 2>&1; then
    echo "build-fat: 64-bit ELF build failed" >&2
    tail -30 "$BUILD/build64.log" >&2
    exit 1
fi

# Build the 32-bit ELF tree with the existing 32-bit toolchain rules.
if ! sh "$ROOT/build-32.sh" --profile="$PROFILE" --out="$WORK32" \
        >"$BUILD/build32.log" 2>&1; then
    echo "build-fat: 32-bit ELF build failed" >&2
    tail -30 "$BUILD/build32.log" >&2
    exit 1
fi

# Compile the host helper that creates and checks FatELF files.
if ! "$CC64" -std=c17 -D_POSIX_C_SOURCE=200809L -D_FILE_OFFSET_BITS=64 \
        -O2 -Wall -Wextra -Wpedantic "$ROOT/tools/fatelf.c" -o "$TOOL" \
        >"$BUILD/tool.log" 2>&1; then
    echo "build-fat: cannot compile tools/fatelf.c" >&2
    tail -20 "$BUILD/tool.log" >&2
    exit 1
fi

mkdir -p "$BUILD/bin"
count=0
for f in "$WORK64"/bin/*; do
    name=${f##*/}
    if [ ! -f "$WORK32/bin/$name" ]; then
        echo "build-fat: missing 32-bit binary: $name" >&2
        exit 1
    fi
    "$TOOL" glue "$BUILD/bin/$name" "$f" "$WORK32/bin/$name"
    chmod 755 "$BUILD/bin/$name"
    count=$((count + 1))
done

# stdbuf preload library: build.sh puts it at the top of the 64-bit tree,
# build-32.sh puts it in bin/.
PRELOAD64="$WORK64/libstdbuf.so"
PRELOAD32="$WORK32/bin/libstdbuf.so"
if [ -f "$PRELOAD64" ] && [ -f "$PRELOAD32" ]; then
    "$TOOL" glue "$BUILD/bin/libstdbuf.so" "$PRELOAD64" "$PRELOAD32"
    chmod 755 "$BUILD/bin/libstdbuf.so"
elif [ -f "$PRELOAD64" ] || [ -f "$PRELOAD32" ]; then
    echo "build-fat: note: libstdbuf.so is missing for one ELF class; skipped" >&2
fi

# Verify every output is a FatELF file with both ELF64 and ELF32 records.
for f in "$BUILD"/bin/*; do
    out=$("$TOOL" verify "$f") || {
        echo "build-fat: invalid FatELF output: $f" >&2
        exit 1
    }
    case "$out" in
        *ELF64*) ;;
        *) echo "build-fat: missing ELF64 record: $f" >&2; exit 1 ;;
    esac
    case "$out" in
        *ELF32*) ;;
        *) echo "build-fat: missing ELF32 record: $f" >&2; exit 1 ;;
    esac
done

{
    echo "ABI=FATELF"
    echo "FORMAT=FATELF(64/32)"
    echo "PROFILE=$PROFILE"
    echo "CC64=$CC64"
} > "$BUILD/FATELF"

echo "Built $count commands in $OUT/bin (FatELF 64/32, profile $PROFILE)"
