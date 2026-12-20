#!/bin/sh
# Additional edge-case tests from PLAN.md section 8.
# POSIX sh only; skips root-only and unsupported cases with a note.

set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=$ROOT/build/bin
TMPBASE=${TMPDIR:-/tmp}
while [ "$TMPBASE" != "/" ] && [ "${TMPBASE%/}" != "$TMPBASE" ]; do
    TMPBASE=${TMPBASE%/}
done
TMP=$TMPBASE/ufo-cu-edge.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
TMP=$(CDPATH= cd "$TMP" && pwd -P)
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
skip=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'FAIL: %s\n' "$1"; }
eq() { if [ "x$2" = "x$3" ]; then ok; else bad "$1 (expected [$2], got [$3])"; fi; }
nonzero() { if [ "$2" -ne 0 ]; then ok; else bad "$1 (expected nonzero)"; fi; }
skipped() { skip=$((skip + 1)); }
sam() { if "$BIN/cmp" -s "$2" "$3"; then ok; else bad "$1"; fi; }

# empty input and missing final newline
: > empty
printf 'abc' > nonewline
eq "wc -l empty" 0 "$("$BIN/wc" -l < empty | tr -d ' ')"
eq "wc -c empty" 0 "$("$BIN/wc" -c < empty | tr -d ' ')"
eq "wc -l no final newline" 0 "$("$BIN/wc" -l < nonewline | tr -d ' ')"
eq "wc -c no final newline" 3 "$("$BIN/wc" -c < nonewline | tr -d ' ')"
printf 'abc' > exp
"$BIN/head" -n 1 nonewline > out; sam "head keeps missing newline" exp out
"$BIN/tail" -n 1 nonewline > out; sam "tail keeps missing newline" exp out
eq "od no final newline" " 61 62 63" "$("$BIN/od" -An -tx1 nonewline)"
"$BIN/nl" nonewline > out; printf '     1\tabc' > exp; sam "nl missing newline" exp out
printf 'abc\n' > expnl
"$BIN/uniq" nonewline > out; sam "uniq adds final newline" expnl out
"$BIN/sort" nonewline > out; sam "sort adds final newline" expnl out

# -- terminator and names starting with a dash
printf 'dash\n' > -dashfile
"$BIN/cat" -- -dashfile > out; printf 'dash\n' > exp; sam "cat -- dash file" exp out
"$BIN/cp" -- -dashfile dashcopy; sam "cp -- dash file" ./-dashfile dashcopy
"$BIN/rm" -- -dashfile; eq "rm -- dash file" 1 "$(test -e ./-dashfile; echo $?)"
printf 'stdin\n' > inf
printf 'stdin\n' | "$BIN/cat" - inf > out
printf 'stdin\nstdin\n' > exp; sam "cat - operand" exp out
"$BIN/mv" -- dashcopy dashmoved; eq "mv --" 0 "$(test -e dashmoved; echo $?)"
"$BIN/touch" -- -tfile; eq "touch -- dash name" 0 "$(test -e ./-tfile; echo $?)"
"$BIN/ls" -- -tfile > out; eq "ls -- dash name" "-tfile" "$(cat out)"
"$BIN/rm" -- -tfile dashmoved

# invalid numeric arguments and parser errors
printf 'a\nb\n' > in
"$BIN/head" -n x in 2>/dev/null; nonzero "head invalid count" $?
"$BIN/tail" -c x in 2>/dev/null; nonzero "tail invalid count" $?
"$BIN/split" -l x in 2>/dev/null; nonzero "split invalid lines" $?
"$BIN/cut" -c x in 2>/dev/null; nonzero "cut invalid range" $?
"$BIN/dd" count=x if=in of=/dev/null 2>/dev/null; nonzero "dd invalid count" $?
"$BIN/od" -N x in 2>/dev/null; nonzero "od invalid count" $?
"$BIN/od" -j x in 2>/dev/null; nonzero "od invalid skip" $?
"$BIN/sleep" abc 2>/dev/null; nonzero "sleep invalid interval" $?
"$BIN/timeout" x "$BIN/true" 2>/dev/null; nonzero "timeout invalid duration" $?
"$BIN/kill" -l 999 2>/dev/null; nonzero "kill invalid signal list" $?
"$BIN/expr" 1 / 0 >/dev/null 2>&1; nonzero "expr divide by zero" $?
"$BIN/test" 1 -eq x 2>/dev/null; nonzero "test invalid integer" $?
"$BIN/printf" '%d' x >/dev/null 2>&1; nonzero "printf invalid number" $?

# closed standard input
"$BIN/cat" <&- >/dev/null 2>&1; nonzero "cat closed stdin" $?
"$BIN/wc" <&- >/dev/null 2>&1; nonzero "wc closed stdin" $?
"$BIN/sort" <&- >/dev/null 2>&1; nonzero "sort closed stdin" $?
"$BIN/head" -n 1 <&- >/dev/null 2>&1; nonzero "head closed stdin" $?
"$BIN/tail" -n 1 <&- >/dev/null 2>&1; nonzero "tail closed stdin" $?
"$BIN/tr" a b <&- >/dev/null 2>&1; nonzero "tr closed stdin" $?
"$BIN/od" <&- >/dev/null 2>&1; nonzero "od closed stdin" $?
"$BIN/cksum" <&- >/dev/null 2>&1; nonzero "cksum closed stdin" $?

# very long line
awk 'BEGIN { for (i = 0; i < 200000; i++) printf "a"; printf "\n" }' > longline
eq "long line bytes" 200001 "$("$BIN/wc" -c < longline | tr -d ' ')"
eq "long line count" 1 "$("$BIN/wc" -l < longline | tr -d ' ')"
eq "long line cut" "aaa" "$("$BIN/cut" -c1-3 longline)"
eq "long line fold lines" 2500 "$("$BIN/fold" -w 80 longline | "$BIN/wc" -l | tr -d ' ')"
"$BIN/sort" longline > /dev/null; eq "long line sort" 0 $?

# hard links and FIFOs
printf 'data\n' > h1
"$BIN/ln" h1 h2; eq "hard link status" 0 $?
eq "hard link count" 2 "$("$BIN/ls" -l h1 | awk '{print $2}')"
printf 'new\n' > h1
"$BIN/cmp" -s h1 h2; eq "hard link shares content" 0 $?
"$BIN/rm" h1; eq "hard link remains" 0 "$(test -f h2; echo $?)"
eq "hard link count after rm" 1 "$("$BIN/ls" -l h2 | awk '{print $2}')"
"$BIN/mkfifo" fifo; eq "mkfifo fifo" 0 $?
( printf 'fifo\n' > fifo ) &
"$BIN/cat" fifo > out
printf 'fifo\n' > exp; sam "cat fifo" exp out
( printf 'a\nb\n' > fifo ) &
"$BIN/timeout" 3 "$BIN/tail" -f fifo > out
printf 'a\nb\n' > exp; sam "tail -f fifo exits at EOF" exp out
( printf 'fifo\n' > fifo ) &
"$BIN/wc" -l < fifo > out
eq "wc fifo" "1" "$(tr -d ' ' < out)"

# deep directory tree
p=deep
mkdir "$p"
i=0
while [ "$i" -lt 250 ]; do
    p="$p/d"
    mkdir "$p" || break
    i=$((i + 1))
done
"$BIN/ls" -R deep > /dev/null; eq "ls -R deep tree" 0 $?
"$BIN/cp" -R deep deepcopy; eq "cp -R deep tree" 0 $?
"$BIN/du" -s deep > /dev/null; eq "du deep tree" 0 $?
"$BIN/rm" -rf deep deepcopy; eq "rm -rf deep tree" 0 $?
eq "deep tree removed" 1 "$(test -e deep; echo $?)"

# file size limit write error
if ( ulimit -f 1 ) 2>/dev/null; then
    "$BIN/dd" if=/dev/zero of=fsize_src bs=1024 count=10 2>/dev/null
    ( ulimit -c 0 2>/dev/null; ulimit -f 1; "$BIN/cat" fsize_src > fsize_out 2>/dev/null; echo $? > fsize_st ) 2>/dev/null
    st=$(cat fsize_st)
    nonzero "cat RLIMIT_FSIZE" "$st"
    ( ulimit -c 0 2>/dev/null; ulimit -f 1; "$BIN/dd" if=fsize_src of=fsize_out2 2>/dev/null; echo $? > fsize_st2 ) 2>/dev/null
    nonzero "dd RLIMIT_FSIZE" "$(cat fsize_st2)"
    rm -f fsize_src fsize_out fsize_out2 fsize_st fsize_st2
else
    skipped
fi

# closed standard output
printf 'x\n' > in2
"$BIN/cat" in2 >&- 2>/dev/null; nonzero "cat closed stdout" $?
"$BIN/echo" hi >&- 2>/dev/null; nonzero "echo closed stdout" $?

# unset environment variables
if ( unset LC_ALL LANG TZ COLUMNS; "$BIN/date" -u +%Y > /dev/null ); then
    ok
else
    bad "date with unset environment"
fi

printf 'edge: passed %d, failed %d, skipped %d\n' "$pass" "$fail" "$skip"
[ "$fail" -eq 0 ]
