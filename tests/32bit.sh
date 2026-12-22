#!/bin/sh
# 32-bit build, ABI, ELF class, large-file and package checks.
# Runtime checks are skipped with a clear record when no 32-bit toolchain exists.
set -u

ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$ROOT" || exit 1

TMP=${TMPDIR:-/tmp}/ufo-cu-32bit.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM

pass=0
fail=0
eq() {
    if [ "x$2" = "x$3" ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); printf 'FAIL: %s (expected [%s], got [%s])\n' "$1" "$2" "$3"; fi
}

# Configure always records the ABI model of the current probe compiler.
for field in ABI_LONG ABI_SIZE_T ABI_OFF_T ABI_TIME_T ABI_DEV_T ABI_INO_T \
             ABI_UID_T ABI_GID_T ABI_PID_T ABI_PTR LFS64; do
    if grep -q "^$field=" config.mk; then pass=$((pass + 1));
    else fail=$((fail + 1)); echo "FAIL: config.mk missing $field"; fi
done

if [ -n "${CC32:-}" ]; then
    :
elif [ -x "$ROOT/.toolchains/i686-musl-gcc" ]; then
    CC32="$ROOT/.toolchains/i686-musl-gcc"
else
    CC32="${CC:-cc} -m32"
fi
cat > "$TMP/probe.c" <<'EOF'
#include <sys/types.h>
#include <sys/stat.h>
#include <time.h>
int main(void) { return sizeof(void *) == 4 ? 0 : 1; }
EOF

have32=0
if $CC32 -std=c17 "$TMP/probe.c" -o "$TMP/probe" >/dev/null 2>&1 &&
   "$TMP/probe" >/dev/null 2>&1; then
    have32=1
fi

if [ "$have32" -eq 0 ]; then
    out=$(sh ./build-32.sh --out=build32-test 2>&1); rc=$?
    if [ "$rc" -ne 0 ] && printf '%s\n' "$out" | grep -q 'not available'; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: build-32 did not fail clearly without a 32-bit toolchain"
    fi
    if [ ! -d build32-test ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); echo "FAIL: build-32 left output directory after preflight failure"; fi

    out=$(sh ./package-32.sh "$TMP/pkg32" 2>&1); rc=$?
    if [ "$rc" -eq 0 ] && printf '%s\n' "$out" | grep -q 'SKIP'; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: package-32 did not record a clear skip"
    fi
    if [ ! -d "$TMP/pkg32" ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); echo "FAIL: package-32 created a package after skip"; fi

    if sh ./tests/largefile.sh >"$TMP/largefile.log" 2>&1; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: host largefile checks"; tail -20 "$TMP/largefile.log"
    fi

    printf '32bit: passed %d, failed %d, runtime skipped (32-bit toolchain not available)\n' "$pass" "$fail"
    [ "$fail" -eq 0 ]
    exit $?
fi

# Real 32-bit toolchain: build GNU tree and run the common suites with CU_BIN.
if WERROR=1 sh ./build-32.sh --profile=gnu --out=build32 >"$TMP/build.log" 2>&1; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: build-32 gnu"; cat "$TMP/build.log"
fi
[ -f build32/ELF32 ] && pass=$((pass + 1)) || { fail=$((fail + 1)); echo "FAIL: missing build32/ELF32 marker"; }
for f in build32/bin/*; do
    case "$(file -b "$f" 2>/dev/null)" in
        *ELF*32-bit*) pass=$((pass + 1)) ;;
        *) fail=$((fail + 1)); echo "FAIL: not ELF32: $f" ;;
    esac
done

# Large sparse file (> 2 GiB) through the 32-bit commands.
B32=$ROOT/build32/bin
truncate -s 3G "$TMP/sparse3g" || exit 1
eq "32 wc -c sparse 3G" 3221225472 "$("$B32/wc" -c < "$TMP/sparse3g" | tr -d ' ')"
eq "32 stat sparse size" 3221225472 "$("$B32/stat" -c '%s' "$TMP/sparse3g")"
eq "32 head sparse bytes" 4 "$("$B32/head" -c 4 "$TMP/sparse3g" | wc -c | tr -d ' ')"
eq "32 tail sparse bytes" 4 "$("$B32/tail" -c 4 "$TMP/sparse3g" | wc -c | tr -d ' ')"
rm -f "$TMP/sparse3g"

for t in run dropin extra edge fuzz profile extra-diff differential largefile; do
    if CU_BIN=$B32 CU_LIBSTDBUF="$ROOT/build32/bin/libstdbuf.so" sh "tests/$t.sh" >"$TMP/$t.log" 2>&1; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: 32-bit suite $t"; tail -20 "$TMP/$t.log"
    fi
done

# BSD profile builds in its own tree and profile suite reads its own profile.
if WERROR=1 sh ./build-32.sh --profile=bsd --out=build32-bsd >"$TMP/build-bsd.log" 2>&1; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: build-32 bsd"; cat "$TMP/build-bsd.log"
fi
if CU_BIN=$ROOT/build32-bsd/bin sh tests/profile.sh >"$TMP/profile-bsd.log" 2>&1; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: 32-bit bsd profile suite"; tail -20 "$TMP/profile-bsd.log"
fi

if sh ./package-32.sh "$TMP/pkg32" >"$TMP/package.log" 2>&1 &&
   [ -x "$TMP/pkg32/bin/cat" ] && [ -f "$TMP/pkg32/MANIFEST" ]; then
    pass=$((pass + 1))
else
    fail=$((fail + 1)); echo "FAIL: package-32"; cat "$TMP/package.log"
fi

printf '32bit: passed %d, failed %d\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
