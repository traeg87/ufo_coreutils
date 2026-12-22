#!/bin/sh
# Large-file, sparse-file, 32-bit boundary, and numeric-overflow checks.
set -u

ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=${CU_BIN:-$ROOT/build/bin}
TMP=${TMPDIR:-/tmp}/ufo-cu-largefile.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
eq() {
    if [ "x$2" = "x$3" ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); printf 'FAIL: %s (expected [%s], got [%s])\n' "$1" "$2" "$3"; fi
}
nonzero() {
    if [ "$2" -ne 0 ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); printf 'FAIL: %s (expected nonzero)\n' "$1"; fi
}

profile=$("$BIN/cat" --version 2>/dev/null | sed -n 's/^Profile: //p')
case "$profile" in gnu) stat_size() { "$BIN/stat" -c '%s' "$1"; } ;;
                 bsd) stat_size() { "$BIN/stat" -f '%z' "$1"; } ;;
                 *) stat_size() { "$BIN/stat" -c '%s' "$1"; } ;; esac

# 3 GiB sparse file crosses the 32-bit signed offset boundary (2 GiB).
"$BIN/truncate" -s 3G sparse3g || { echo "FAIL: truncate 3G"; exit 1; }
eq "stat sparse3g size" 3221225472 "$(stat_size sparse3g)"
eq "wc sparse3g bytes" 3221225472 "$("$BIN/timeout" 5 "$BIN/wc" -c < sparse3g | tr -d ' ')"
eq "head sparse3g bytes" 4 "$("$BIN/timeout" 5 "$BIN/head" -c 4 sparse3g | "$BIN/wc" -c | tr -d ' ')"
eq "tail sparse3g bytes" 4 "$("$BIN/timeout" 5 "$BIN/tail" -c 4 sparse3g | "$BIN/wc" -c | tr -d ' ')"
ddbytes=$("$BIN/timeout" 5 "$BIN/dd" if=sparse3g bs=1 skip=2147483648 count=4 2>/dev/null | "$BIN/wc" -c | tr -d ' ')
eq "dd sparse3g skip 2GiB bytes" 4 "$ddbytes"
duout=$("$BIN/timeout" 5 "$BIN/du" -s sparse3g 2>/dev/null | awk '{print $1}')
case "$duout" in ''|*[!0-9]*) fail=$((fail + 1)); echo "FAIL: du sparse3g output [$duout]" ;;
               *) pass=$((pass + 1)) ;; esac
# split counters and parsers reject values that overflow 32-bit or 64-bit limits.
"$BIN/split" -n 184467440737095516160 sparse3g 2>/dev/null; nonzero "split -n huge rejected" $?
"$BIN/split" -b 184467440737095516160 sparse3g 2>/dev/null; nonzero "split -b huge rejected" $?
"$BIN/split" -l 184467440737095516160 sparse3g 2>/dev/null; nonzero "split -l huge rejected" $?
rm -f sparse3g xa* xab* xac* xad*

# time_t boundaries: pre-1970 and the 32-bit signed 2038 boundary.
eq "date epoch 0" 0 "$(TZ=UTC0 "$BIN/date" -d '1970-01-01 00:00:00 UTC' +%s)"
eq "date 2038-01-19 UTC" 2147483647 "$(TZ=UTC0 "$BIN/date" -d '2038-01-19 03:14:07 UTC' +%s)"
"$BIN/touch" -d '2038-01-19T03:14:07Z' t2038 2>/dev/null
if [ $? -eq 0 ]; then pass=$((pass + 1));
else fail=$((fail + 1)); echo "FAIL: touch 2038 boundary"; fi
# Out-of-range values must fail cleanly, not crash or wrap.
"$BIN/date" -u -d '@9223372036854775807' +%s >/dev/null 2>&1; st=$?
if [ "$st" -gt 0 ] && [ "$st" -lt 125 ]; then pass=$((pass + 1)); else
    fail=$((fail + 1)); echo "FAIL: date huge timestamp status [$st]"; fi
"$BIN/date" -u -d '@-99999999999999999999' +%s >/dev/null 2>&1; nonzero "date overflow timestamp rejected" $?
"$BIN/touch" -d '9999-12-31T23:59:59Z' t9999 >/dev/null 2>&1; st=$?
if [ "$st" -eq 0 ] || { [ "$st" -gt 0 ] && [ "$st" -lt 125 ]; }; then pass=$((pass + 1)); else
    fail=$((fail + 1)); echo "FAIL: touch far timestamp crashed [$st]"; fi
"$BIN/sleep" 1e100 >/dev/null 2>&1; nonzero "sleep huge interval rejected" $?
"$BIN/timeout" 1e100 "$BIN/true" >/dev/null 2>&1; nonzero "timeout huge duration rejected" $?
rm -f t2038 t9999

# Device number decoding: show major/minor for /dev/null without error.
if [ -e /dev/null ]; then
    "$BIN/stat" -c '%t %T %d %i' /dev/null >/dev/null 2>&1; eq "stat device decode" 0 $?
    "$BIN/ls" -l /dev/null >/dev/null 2>&1; eq "ls device decode" 0 $?
fi

# Field/list parsers reject overflow instead of wrapping.
printf 'a:b\n' > joinin
"$BIN/join" -1 184467440737095516160 joinin joinin 2>/dev/null; nonzero "join huge field rejected" $?
"$BIN/cut" -f 184467440737095516160 joinin 2>/dev/null; nonzero "cut huge field rejected" $?

printf 'largefile: passed %d, failed %d\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
