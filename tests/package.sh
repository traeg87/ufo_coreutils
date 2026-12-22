#!/bin/sh
# Package layout check: install every program and one manual page per program.
set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
TMP=${TMPDIR:-/tmp}/ufo-cu-package.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
trap 'rm -rf "$TMP"' EXIT HUP INT TERM

if ! command -v make >/dev/null 2>&1; then
    echo "package: skipped (make not found)"
    exit 0
fi

make -C "$ROOT" install DESTDIR="$TMP" PREFIX=/usr/local >"$TMP/install.log" 2>&1
rc=$?
if [ "$rc" -ne 0 ]; then
    echo "FAIL: make install status $rc"
    tail -20 "$TMP/install.log"
    exit 1
fi

BIN="$TMP/usr/local/bin"
MAN="$TMP/usr/local/share/man/man1"
pass=0
fail=0
count=0
for src in "$ROOT"/src/*.c; do
    name=${src##*/}
    name=${name%.c}
    count=$((count + 1))
    if [ -x "$BIN/$name" ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: missing program $name"; fi
    if [ -s "$MAN/$name.1" ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: missing man page $name.1"; fi
done
if [ -x "$BIN/[" ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: missing program ["; fi
if [ -s "$MAN/[.1" ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: missing man page [.1"; fi
"$BIN/[" a = a ']' 2>/dev/null
if [ "$?" -eq 0 ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: [ alias true status"; fi
"$BIN/[" a = b ']' 2>/dev/null
if [ "$?" -eq 1 ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: [ alias false status"; fi
# The stdbuf preload library must be installed with stdbuf when built.
if [ -f "$ROOT/build/libstdbuf.so" ]; then
    if [ -r "$BIN/libstdbuf.so" ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: missing libstdbuf.so"; fi
    if printf 'hi\n' | "$BIN/stdbuf" -oL "$BIN/cat" 2>/dev/null | grep -qx hi; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1)); echo "FAIL: installed stdbuf preload";
    fi
fi
# Every built command must be installed under the same name.
for f in "$ROOT"/build/bin/*; do
    name=${f##*/}
    if [ -x "$BIN/$name" ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: built command not installed: $name"; fi
done
# The install tree must not contain stale or extra pages.
for f in "$MAN"/*.1; do
    [ -e "$f" ] || continue
    name=${f##*/}
    name=${name%.1}
    if [ ! -f "$ROOT/src/$name.c" ] && [ "$name" != "[" ]; then
        fail=$((fail + 1)); echo "FAIL: extra man page $name.1"
    fi
done
# The install bin directory must not contain stale extra commands.
for f in "$BIN"/*; do
    [ -e "$f" ] || continue
    name=${f##*/}
    [ "$name" = "libstdbuf.so" ] && continue
    if [ ! -f "$ROOT/src/$name.c" ] && [ "$name" != "[" ]; then
        fail=$((fail + 1)); echo "FAIL: extra installed command $name"
    fi
done
printf 'package: programs %d, checks passed %d, failed %d\n' "$((count + 1))" "$pass" "$fail"
[ "$fail" -eq 0 ]
