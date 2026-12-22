#!/bin/sh
# Check behavior that depends on the build profile (gnu, bsd, or posix).
set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=${CU_BIN:-$ROOT/build/bin}
TMP=${TMPDIR:-/tmp}/ufo-cu-profile.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
eq() {
    if [ "x$2" = "x$3" ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); printf 'FAIL: %s (expected [%s], got [%s])\n' "$1" "$2" "$3"; fi
}

printf 'hello' > f
ver=$("$BIN/cat" --version 2>/dev/null | sed -n 's/^Profile: //p')
if [ -z "$ver" ] && [ -x "$BIN/cat" ] && [ ! -x "$BIN/stat" ]; then
    ver=posix
fi
eq "profile name present" 1 "$([ -n "$ver" ] && echo 1 || echo 0)"
case "$ver" in
    gnu)
        eq "gnu stat -c size" 5 "$("$BIN/stat" -c '%s' f)"
        eq "gnu stat -f file system" 0 "$("$BIN/stat" -f f >/dev/null 2>&1; echo $?)"
        eq "gnu ls long mode length" 0 "$("$BIN/ls" -l f | awk '{print length($1)}' | grep -Eq '^1[01]$' && echo 0 || echo 1)"
        ;;
    bsd)
        eq "bsd stat -f size" 5 "$("$BIN/stat" -f '%z' f)"
        eq "bsd stat -f name" 'f' "$("$BIN/stat" -f '%N' f)"
        eq "bsd stat -f newline" 1 "$("$BIN/stat" -f '%s' f | wc -l | tr -d ' ')"
        eq "bsd stat -n no newline" 0 "$("$BIN/stat" -n -f '%s' f | wc -l | tr -d ' ')"
        eq "bsd stat -l" 0 "$("$BIN/stat" -l f | grep -Eq '^-.* f$' ; echo $?)"
        eq "bsd stat -s" 0 "$("$BIN/stat" -s f | grep -q 'st_size=5' ; echo $?)"
        eq "bsd stat default" 0 "$("$BIN/stat" f | grep -Eq '^[0-9]+ [0-9]+ [-dl][rwx-]{9} [0-9]+ [^ ]+ [^ ]+ [0-9]+ [0-9]+ "[^"]*" "[^"]*" "[^"]*" "[^"]*" [0-9]+ [0-9]+ 0 f$' ; echo $?)"
        eq "bsd stat -t year" 0 "$(TZ=UTC0 "$BIN/stat" -t '%Y' -f '%Sa|%Sm' f | grep -Eq '^[0-9][0-9][0-9][0-9]\|[0-9][0-9][0-9][0-9]$' ; echo $?)"
        eq "bsd stat -x verbose" 0 "$("$BIN/stat" -x f | grep -q 'File:' ; echo $?)"
        eq "bsd stat flags" 0 "$("$BIN/stat" -f '%#Xf' f)"
        eq "bsd stat block size" 0 "$([ "$("$BIN/stat" -f '%k' f)" -ge 512 ] && echo 0 || echo 1)"
        if [ -d /sys/fs/selinux ]; then
            eq "bsd ls no selinux dot" 10 "$("$BIN/ls" -l f | awk '{print length($1)}')"
        fi
        ;;
    posix)
        eq "posix long option rejected" 2 "$("$BIN/cat" --version >/dev/null 2>&1; echo $?)"
        eq "posix only POSIX commands" 1 "$([ -x "$BIN/stat" ] && echo 0 || echo 1)"
        eq "posix command count" 67 "$(ls "$BIN" | wc -l | tr -d ' ')"
        eq "posix no [ alias missing" 0 "$([ -x "$BIN/[" ] && echo 0 || echo 1)"
        eq "posix option stops at operand" 1 "$("$BIN/head" f -n 1 >/dev/null 2>&1; echo $?)"
        eq "posix GNU date option rejected" 2 "$("$BIN/date" -d @0 >/dev/null 2>&1; echo $?)"
        eq "posix GNU sort option rejected" 2 "$(printf '1\n' | "$BIN/sort" -V >/dev/null 2>&1; echo $?)"
        eq "posix GNU ls long option rejected" 2 "$("$BIN/ls" --color=always f >/dev/null 2>&1; echo $?)"
        eq "posix GNU dd operand rejected" 1 "$(printf x | "$BIN/dd" status=none >/dev/null 2>&1; echo $?)"
        "$BIN/dd" if=/dev/zero of=bsfile bs=4096 count=1 2>/dev/null
        eq "posix ls default 512 blocks" 8 "$("$BIN/ls" -s bsfile | awk '{print $1}')"
        eq "posix du default 512 blocks" 8 "$("$BIN/du" bsfile | awk '{print $1}')"
        eq "posix df default 512 blocks" 1 "$("$BIN/df" -P . | grep -c '512-blocks')"
        rm -f bsfile
        ;;
    *)
        fail=$((fail + 1)); echo "FAIL: unknown profile [$ver]"
        ;;
esac

printf 'profile(%s): passed %d, failed %d\n' "$ver" "$pass" "$fail"
[ "$fail" -eq 0 ]
