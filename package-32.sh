#!/bin/sh
# Build and package a separate 32-bit tree in out/ufo-coreutils-32/.
# Never writes to build/ or out/ufo-coreutils/.
set -eu

ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)
OUTDIR=${1:-out/ufo-coreutils-32}
case "$OUTDIR" in
    /*) ;;
    *) OUTDIR="$ROOT/$OUTDIR" ;;
esac

if [ ! -x "$ROOT/build32/bin/cat" ] || [ ! -f "$ROOT/build32/ELF32" ]; then
    if ! sh "$ROOT/build-32.sh" --out=build32; then
        echo "package-32: SKIP: this platform cannot build 32-bit binaries (see message above)" >&2
        echo "package-32: no 32-bit package was created" >&2
        exit 0
    fi
fi

rm -rf "$OUTDIR"
mkdir -p "$OUTDIR/bin" "$OUTDIR/man"
cp -p "$ROOT"/build32/bin/* "$OUTDIR/bin/"
cp -p "$ROOT"/man/*.1 "$OUTDIR/man/"

check_elf32() {
    f=$1
    if command -v file >/dev/null 2>&1; then
        file -b "$f" 2>/dev/null | grep -q 'ELF.*32-bit' || {
            echo "package-32: not ELF class 32: $f" >&2; exit 1; }
    elif command -v readelf >/dev/null 2>&1; then
        readelf -h "$f" 2>/dev/null | grep -q 'Class:.*ELF32' || {
            echo "package-32: not ELF class 32: $f" >&2; exit 1; }
    else
        echo "package-32: need file or readelf to check ELF class 32" >&2
        exit 1
    fi
}

count=0
for src in "$ROOT"/src/*.c; do
    name=${src##*/}; name=${name%.c}
    [ -x "$OUTDIR/bin/$name" ] || { echo "package-32: missing command: $name" >&2; exit 1; }
    check_elf32 "$OUTDIR/bin/$name"
    [ -f "$OUTDIR/man/$name.1" ] || { echo "package-32: missing manual page: $name.1" >&2; exit 1; }
    count=$((count + 1))
done
[ -x "$OUTDIR/bin/[" ] || { echo "package-32: missing [ alias" >&2; exit 1; }
check_elf32 "$OUTDIR/bin/["
if [ -f "$OUTDIR/bin/libstdbuf.so" ]; then
    check_elf32 "$OUTDIR/bin/libstdbuf.so"
fi

{
    echo "package=ufo-coreutils-32"
    echo "abi=ELF32"
    echo "utility_count=$count"
    sed -n 's/^PROFILE=//p' "$ROOT/build32/config.mk" 2>/dev/null | sed 's/^/profile=/'
    echo "bin:"
    ls -1 "$OUTDIR/bin" | sed 's/^/  /'
    echo "man:"
    ls -1 "$OUTDIR/man" | sed 's/^/  /'
} > "$OUTDIR/MANIFEST"

echo "package-32: created $OUTDIR ($count utilities, all ELF32)"
