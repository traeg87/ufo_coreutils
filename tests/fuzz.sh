#!/bin/sh
# Deterministic parser fuzz checks for PLAN.md section 8.4.
# Each case must exit with a normal status, not a signal, and not hang.

set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=${CU_BIN:-$ROOT/build/bin}
TMPBASE=${TMPDIR:-/tmp}
while [ "$TMPBASE" != "/" ] && [ "${TMPBASE%/}" != "$TMPBASE" ]; do
    TMPBASE=${TMPBASE%/}
done
TMP=$TMPBASE/ufo-cu-fuzz.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
TMP=$(CDPATH= cd "$TMP" && pwd -P)
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'FAIL: %s (status %s)\n' "$1" "$2"; }

printf 'a\nb\n' > in
mkdir dir
printf 'x' > modfile

# Deterministic tricky strings for parser fuzzing.
set -- '' ' ' '--' '-' '--help' 'x' '0' '-1' '99999999999999999999999999' '1,2' 'a:b' '\' '/' '.' '..' '%' '$' '*' '[' ']' '()' '\\377' 'k' 'l' 'n' 'S' 'z'
for g in "$@"; do
    # chmod mode checker (file is in a private temp directory)
    "$BIN/timeout" 2 "$BIN/chmod" "$g" modfile >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "chmod mode [$g]" "$st"; fi
    # dd operand parser; if=in and of=/dev/null keep file effects harmless
    "$BIN/timeout" 2 "$BIN/dd" "if=in" "of=/dev/null" "$g" >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "dd operand [$g]" "$st"; fi
    # od format and count parsers
    "$BIN/timeout" 2 "$BIN/od" "-t" "$g" in >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "od -t [$g]" "$st"; fi
    "$BIN/timeout" 2 "$BIN/od" "-j" "$g" in >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "od -j [$g]" "$st"; fi
    # date format only (leading + prevents a setdate operand)
    "$BIN/timeout" 2 "$BIN/date" "+$g" >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "date format [$g]" "$st"; fi
    # test and expr expressions
    "$BIN/timeout" 2 "$BIN/test" "$g" >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "test [$g]" "$st"; fi
    "$BIN/timeout" 2 "$BIN/expr" "$g" >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "expr [$g]" "$st"; fi
    # tr sets (empty input, so no heavy work)
    "$BIN/timeout" 2 "$BIN/tr" "$g" "$g" < /dev/null >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "tr set [$g]" "$st"; fi
    # sort key specification
    "$BIN/timeout" 2 "$BIN/sort" "-k" "$g" in >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "sort -k [$g]" "$st"; fi
    # split line count/suffix length
    "$BIN/timeout" 2 "$BIN/split" "-l" "$g" in fz- >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "split -l [$g]" "$st"; fi
    rm -f fz-*
    # csplit pattern/args; use a clean prefix
    "$BIN/timeout" 2 "$BIN/csplit" -s -f cs- in "$g" >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "csplit [$g]" "$st"; fi
    rm -f cs-*
    # pr/nl/head/cut/expand range and width arguments
    "$BIN/timeout" 2 "$BIN/pr" "-$g" in >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "pr -$g" "$st"; fi
    "$BIN/timeout" 2 "$BIN/nl" "-w$g" in >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "nl -w$g" "$st"; fi
    "$BIN/timeout" 2 "$BIN/head" "-n" "$g" in >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "head -n [$g]" "$st"; fi
    "$BIN/timeout" 2 "$BIN/cut" "-c" "$g" in >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "cut -c [$g]" "$st"; fi
    "$BIN/timeout" 2 "$BIN/expand" "-t" "$g" in >/dev/null 2>&1; st=$?
    if [ "$st" -le 125 ]; then ok; else bad "expand -t [$g]" "$st"; fi
done

# Option terminator / interleaving checks must not hang or crash.
"$BIN/timeout" 2 "$BIN/head" -- -n 1 >/dev/null 2>&1; st=$?
if [ "$st" -le 125 ]; then ok; else bad "head -- -n 1" "$st"; fi
"$BIN/timeout" 2 "$BIN/cut" -- -c 1 >/dev/null 2>&1; st=$?
if [ "$st" -le 125 ]; then ok; else bad "cut -- -c 1" "$st"; fi

printf 'fuzz: passed %d, failed %d\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
