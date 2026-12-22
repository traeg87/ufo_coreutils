#!/bin/sh
# Build and test a 32-bit glibc tree with AddressSanitizer and UBSan.
# Uses .toolchains/i686-glibc-gcc from setup-32-glibc.sh (or CC32).
set -u

ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$ROOT" || exit 1

TMP=${TMPDIR:-/tmp}/ufo-cu-32san.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM

pass=0
fail=0
check() {
    if [ "$2" -eq 0 ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); echo "FAIL: $1"; fi
}

if [ -n "${CC32:-}" ]; then
    :
elif [ -x "$ROOT/.toolchains/i686-glibc-gcc" ]; then
    CC32="$ROOT/.toolchains/i686-glibc-gcc"
else
    echo "32bit-sanitizer: SKIP: no 32-bit glibc toolchain"
    echo "32bit-sanitizer: run sh ./setup-32-glibc.sh first"
    exit 0
fi

ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=1}
export ASAN_OPTIONS

# Check that the 32-bit sanitizer runtime works before building.
cat > "$TMP/asan.c" <<'EOF'
#include <stdlib.h>
int main(void) { char * volatile p = malloc(4); p[4] = 1; free(p); return 0; }
EOF
if "$CC32" -std=c17 -O1 -g -fsanitize=address \
        "$TMP/asan.c" -o "$TMP/asan" >"$TMP/asan.log" 2>&1; then
    out=$("$TMP/asan" 2>&1 || true)
    case "$out" in
        *AddressSanitizer*) pass=$((pass + 1)) ;;
        *) fail=$((fail + 1)); echo "FAIL: 32-bit AddressSanitizer probe"; printf '%s\n' "$out" ;;
    esac
else
    fail=$((fail + 1)); echo "FAIL: cannot link 32-bit AddressSanitizer probe"
    cat "$TMP/asan.log"
fi

cat > "$TMP/ubsan.c" <<'EOF'
#include <stdio.h>
int main(void) { volatile int x = 2147483647; x += 1; printf("%d\n", x); return 0; }
EOF
if "$CC32" -std=c17 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined \
        "$TMP/ubsan.c" -o "$TMP/ubsan" >"$TMP/ubsan.log" 2>&1; then
    out=$("$TMP/ubsan" 2>&1 || true)
    case "$out" in
        *"runtime error"*) pass=$((pass + 1)) ;;
        *) fail=$((fail + 1)); echo "FAIL: 32-bit UBSan probe"; printf '%s\n' "$out" ;;
    esac
else
    fail=$((fail + 1)); echo "FAIL: cannot link 32-bit UBSan probe"
    cat "$TMP/ubsan.log"
fi

SAN_CFLAGS=${SAN_CFLAGS:-"-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"}
if CFLAGS="$SAN_CFLAGS" CC32="$CC32" WERROR=1 sh ./build-32.sh \
        --profile=gnu --out=build32-san >"$TMP/build.log" 2>&1; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: 32-bit sanitizer build"; tail -40 "$TMP/build.log"
fi

if [ -x build32-san/bin/ls ] && [ -f build32-san/ELF32 ]; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: missing build32-san tree"
fi

if command -v readelf >/dev/null 2>&1 &&
   readelf -d build32-san/bin/ls 2>/dev/null | grep -q 'libasan'; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: sanitizer binary does not link libasan"
fi
if command -v readelf >/dev/null 2>&1 &&
   readelf -d build32-san/bin/ls 2>/dev/null | grep -q 'libubsan'; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: sanitizer binary does not link libubsan"
fi

for f in build32-san/bin/*; do
    case "$(file -b "$f" 2>/dev/null)" in
        *ELF*32-bit*) pass=$((pass + 1)) ;;
        *) fail=$((fail + 1)); echo "FAIL: not ELF32: $f" ;;
    esac
done

# 3 GiB sparse file through the 32-bit sanitizer commands.
S32=$ROOT/build32-san/bin
if truncate -s 3G "$TMP/sparse3g" 2>/dev/null; then
    got=$("$S32/wc" -c < "$TMP/sparse3g" | tr -d ' ')
    check "32 san wc -c sparse 3G" "$([ "$got" = 3221225472 ] && echo 0 || echo 1)"
    got=$("$S32/stat" -c '%s' "$TMP/sparse3g")
    check "32 san stat size" "$([ "$got" = 3221225472 ] && echo 0 || echo 1)"
    got=$("$S32/head" -c 4 "$TMP/sparse3g" | wc -c | tr -d ' ')
    check "32 san head bytes" "$([ "$got" = 4 ] && echo 0 || echo 1)"
    rm -f "$TMP/sparse3g"
else
    fail=$((fail + 1)); echo "FAIL: cannot create sparse test file"
fi

for t in run dropin extra edge fuzz profile extra-diff differential largefile; do
    if CU_BIN=$S32 CU_LIBSTDBUF="$ROOT/build32-san/bin/libstdbuf.so" \
            sh "tests/$t.sh" >"$TMP/$t.log" 2>&1; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: 32-bit sanitizer suite $t"; tail -20 "$TMP/$t.log"
    fi
done

printf '32bit-sanitizer: passed %d, failed %d\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
