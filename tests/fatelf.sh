#!/bin/sh
# Build-check the FatELF (64/32) format option.
# Runtime checks need a working 32-bit compiler; otherwise the test skips cleanly.
set -u

ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$ROOT" || exit 1

TMP=${TMPDIR:-/tmp}/ufo-cu-fatelf.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM

pass=0
fail=0
eq() {
    if [ "x$2" = "x$3" ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); printf 'FAIL: %s (expected [%s], got [%s])\n' "$1" "$2" "$3"; fi
}

if [ -n "${CC32:-}" ]; then
    :
elif [ -x "$ROOT/.toolchains/i686-musl-gcc" ]; then
    CC32="$ROOT/.toolchains/i686-musl-gcc"
else
    CC32="${CC:-cc} -m32"
fi
cat > "$TMP/probe.c" <<'EOF'
#include <sys/types.h>
int main(void) { return sizeof(void *) == 4 ? 0 : 1; }
EOF
have32=0
if $CC32 -std=c17 "$TMP/probe.c" -o "$TMP/probe" >/dev/null 2>&1 &&
   "$TMP/probe" >/dev/null 2>&1; then
    have32=1
fi
if [ "$have32" -eq 0 ]; then
    echo "fatelf: SKIP: no working 32-bit compiler"
    exit 0
fi

if WERROR=1 sh ./build.sh --format=fatelf --profile=gnu \
        --out="$TMP/fat" >"$TMP/build.log" 2>&1; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: build.sh --format=fatelf"; tail -30 "$TMP/build.log"
fi

TOOL="$TMP/fat/fatelf"
if [ -x "$TOOL" ] && [ -f "$TMP/fat/FATELF" ]; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: missing fat build helpers or FATELF marker"
fi

# Every utility must be a valid FatELF with both ELF64 and ELF32 records.
count=0
if [ -x "$TOOL" ]; then
    for src in src/*.c; do
        name=${src##*/}; name=${name%.c}
        f="$TMP/fat/bin/$name"
        if [ ! -x "$f" ]; then
            fail=$((fail + 1)); echo "FAIL: missing FatELF command: $name"
            continue
        fi
        out=$("$TOOL" verify "$f" 2>&1)
        case "$out" in
            *ELF64*ELF32*|*ELF32*ELF64*) pass=$((pass + 1)) ;;
            *) fail=$((fail + 1)); echo "FAIL: bad FatELF for $name: $out" ;;
        esac
        count=$((count + 1))
    done
    if [ -x "$TMP/fat/bin/[" ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); echo "FAIL: missing FatELF ["; fi
fi

# Extract and run both embedded ELF classes for a few commands.
if [ -x "$TOOL" ] && [ -x "$TMP/fat/bin/cat" ]; then
    "$TOOL" extract "$TMP/fat/bin/cat" 64 "$TMP/cat64" >/dev/null 2>&1
    "$TOOL" extract "$TMP/fat/bin/cat" 32 "$TMP/cat32" >/dev/null 2>&1
    if [ -x "$TMP/cat64" ] && [ "$(printf 'a\nb\n' | "$TMP/cat64")" = "$(printf 'a\nb')" ]; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: extracted ELF64 cat"
    fi
    if [ -x "$TMP/cat32" ] && [ "$(printf 'a\nb\n' | "$TMP/cat32")" = "$(printf 'a\nb')" ]; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: extracted ELF32 cat"
    fi
    "$TOOL" extract "$TMP/fat/bin/wc" 64 "$TMP/wc64" >/dev/null 2>&1
    "$TOOL" extract "$TMP/fat/bin/wc" 32 "$TMP/wc32" >/dev/null 2>&1
    printf 'one two three\n' > "$TMP/input"
    if [ -x "$TMP/wc64" ] && [ "$("$TMP/wc64" -w < "$TMP/input" | tr -d ' ')" = 3 ]; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: extracted ELF64 wc"
    fi
    if [ -x "$TMP/wc32" ] && [ "$("$TMP/wc32" -w < "$TMP/input" | tr -d ' ')" = 3 ]; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: extracted ELF32 wc"
    fi
fi

# The two single-ELF format options must still select their own build trees.
if WERROR=1 sh ./build.sh --format=elf64 --out="$TMP/elf64" >"$TMP/elf64.log" 2>&1 &&
   [ -x "$TMP/elf64/bin/cat" ] &&
   file -b "$TMP/elf64/bin/cat" 2>/dev/null | grep -q 'ELF 64-bit'; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: build.sh --format=elf64"; tail -20 "$TMP/elf64.log"
fi
if WERROR=1 sh ./build.sh --format=elf32 --out="$TMP/elf32" >"$TMP/elf32.log" 2>&1 &&
   [ -x "$TMP/elf32/bin/cat" ] &&
   file -b "$TMP/elf32/bin/cat" 2>/dev/null | grep -q 'ELF 32-bit'; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: build.sh --format=elf32"; tail -20 "$TMP/elf32.log"
fi

printf 'fatelf: %d commands, passed %d, failed %d\n' "$count" "$pass" "$fail"
[ "$fail" -eq 0 ]
