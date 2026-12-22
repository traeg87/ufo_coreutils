#!/bin/sh
# Differential tests: compare our utilities with host reference tools.
# Compares stdout bytes and exit status for successful runs, and resulting
# files for file operations. Diagnostic wording is never compared.
# Known POSIX-permitted differences are listed in docs/DIFFERENTIAL.md.

set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=${CU_BIN:-$ROOT/build/bin}
TMPBASE=${TMPDIR:-/tmp}
while [ "$TMPBASE" != "/" ] && [ "${TMPBASE%/}" != "$TMPBASE" ]; do
    TMPBASE=${TMPBASE%/}
done
TMP=$TMPBASE/ufo-cu-diff.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
TMP=$(CDPATH= cd "$TMP" && pwd -P)
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
skip=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'FAIL: %s\n' "$1"; }
skipped() { skip=$((skip + 1)); }

refpath() {
    tool=$1
    for p in "/usr/bin/$tool" "/bin/$tool"; do
        if [ -x "$p" ]; then printf '%s\n' "$p"; return 0; fi
    done
    q=$(command -v "$tool" 2>/dev/null) || return 1
    case "$q" in
        /*) printf '%s\n' "$q"; return 0 ;;
        *) return 1 ;;
    esac
}

# cmp_out DESC TOOL INPUT ARGS...
cmp_out() {
    desc=$1; tool=$2; input=$3; shift 3
    ref=$(refpath "$tool") || { skipped; return; }
    if [ ! -x "$BIN/$tool" ]; then skipped; return; fi
    LC_ALL=C TZ=UTC0 "$BIN/$tool" "$@" < "$input" > ours.out 2>/dev/null; os=$?
    LC_ALL=C TZ=UTC0 "$ref" "$@" < "$input" > ref.out 2>/dev/null; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then
        ok
    else
        bad "$desc (status ours=$os ref=$rs)"
    fi
}

# Collapse blank runs; used where POSIX permits padding (wc, uniq -c).
normout() { tr -s ' \t' ' ' < "$1" | sed 's/^ //; s/ $//'; }

# cmp_out_ws DESC TOOL INPUT ARGS... (compare with blank runs collapsed)
cmp_out_ws() {
    desc=$1; tool=$2; input=$3; shift 3
    ref=$(refpath "$tool") || { skipped; return; }
    if [ ! -x "$BIN/$tool" ]; then skipped; return; fi
    LC_ALL=C TZ=UTC0 "$BIN/$tool" "$@" < "$input" > ours.out 2>/dev/null; os=$?
    LC_ALL=C TZ=UTC0 "$ref" "$@" < "$input" > ref.out 2>/dev/null; rs=$?
    normout ours.out > ours.norm; normout ref.out > ref.norm
    if [ "$os" = "$rs" ] && cmp -s ours.norm ref.norm; then
        ok
    else
        bad "$desc (status ours=$os ref=$rs)"
    fi
}

# cmp_out_host_ok DESC TOOL INPUT ARGS... (skip if host rejects the form)
cmp_out_host_ok() {
    desc=$1; tool=$2; input=$3; shift 3
    ref=$(refpath "$tool") || { skipped; return; }
    if [ ! -x "$BIN/$tool" ]; then skipped; return; fi
    LC_ALL=C TZ=UTC0 "$ref" "$@" < "$input" > ref.out 2>/dev/null; rs=$?
    if [ "$rs" -ne 0 ]; then skipped; return; fi
    LC_ALL=C TZ=UTC0 "$BIN/$tool" "$@" < "$input" > ours.out 2>/dev/null; os=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then
        ok
    else
        bad "$desc (status ours=$os ref=$rs)"
    fi
}

# cmp_status DESC TOOL ARGS...
cmp_status() {
    desc=$1; tool=$2; shift 2
    ref=$(refpath "$tool") || { skipped; return; }
    if [ ! -x "$BIN/$tool" ]; then skipped; return; fi
    LC_ALL=C TZ=UTC0 "$BIN/$tool" "$@" < /dev/null > ours.out 2>/dev/null; os=$?
    LC_ALL=C TZ=UTC0 "$ref" "$@" < /dev/null > ref.out 2>/dev/null; rs=$?
    if [ "$os" = "$rs" ]; then ok; else bad "$desc (status ours=$os ref=$rs)"; fi
}

# Fixtures
printf 'apple\nbanana\ncherry\napple\n' > words
printf 'alpha\nbeta\ngamma\n' > sorted1
printf 'beta\ndelta\nepsilon\n' > sorted2
printf 'a b c\n' > c1
printf 'a c d\n' > c2
printf 'b 2\na 10\nc 1\nb 2\n' > snums
printf '1:a\n2:b\n' > f1
printf '1:x\n3:y\n' > f2
printf 'a:b:c\n1:2:3\nnocolon\n' > fields
printf 'x a\nx a\ny b\n' > uniqin
printf 'xxa\nyya\n' > uniqskip
printf 'a\tb\tc\n' > tabs
printf '  hi there\n' > foldin
printf 'abc' > nonewline
: > empty
printf 'a\000b\n' > binary
mkdir dir && printf one > dir/a && printf two > dir/b && mkdir -p dir/sub && printf three > dir/sub/c
ln -s dir/a slink

# basename / dirname
cmp_out "basename simple" basename /dev/null /a/b/c.txt
cmp_out "basename suffix" basename /dev/null /a/b/c.txt .txt
cmp_out "basename root" basename /dev/null /
cmp_out "dirname simple" dirname /dev/null /a/b/c.txt
cmp_out "dirname root" dirname /dev/null /
cmp_out "dirname relative" dirname /dev/null a/b

# cat / wc
cmp_out "cat words" cat words words
cmp_out "cat empty" cat empty empty
cmp_out "cat binary" cat binary binary
cmp_out_ws "wc -l" wc words -l
cmp_out_ws "wc -w" wc words -w
cmp_out_ws "wc -c" wc binary -c
cmp_out_ws "wc -m C" wc words -m
cmp_out_ws "wc multiple" wc /dev/null -l -w -c words sorted1
cmp_out_ws "wc no newline" wc nonewline -l -c

# head / tail
cmp_out "head -n 2" head words -n 2
cmp_out "head -c 3" head words -c 3
cmp_out_host_ok "head -n 0" head words -n 0
cmp_out_host_ok "head -n -2" head words -n -2
cmp_out "tail -n 2" tail words -n 2
cmp_out "tail -n +2" tail words -n +2
cmp_out "tail -c 3" tail words -c 3
cmp_out "tail -c +2" tail words -c +2
cmp_out "tail empty" tail empty -n 1

# cut / paste / tr / fold / expand / unexpand
cmp_out "cut fields" cut fields -d: -f2
cmp_out "cut fields list" cut fields -d: -f1,3
cmp_out "cut fields -s" cut fields -d: -f1 -s
cmp_out "cut chars" cut words -c2-3
cmp_out "cut bytes" cut fields -b1-2
cmp_out "paste parallel" paste /dev/null -d, sorted1 sorted2
cmp_out "paste serial" paste sorted1 -s -d, -
cmp_out "paste default" paste sorted1 sorted2
cmp_out "tr upper" tr words a-z A-Z
cmp_out "tr delete" tr words -d 'aeiou'
cmp_out "tr squeeze" tr words -s 'a'
cmp_out "tr complement" tr words -c a X
cmp_out "fold width" fold foldin -w 4
case $(uname -s 2>/dev/null) in
    NetBSD|OpenBSD) skipped ;;
    *) cmp_out "fold spaces" fold foldin -s -w 4 ;;
esac
cmp_out "expand tab" expand tabs -t 4
cmp_out "expand list" expand tabs -t 2,4
cmp_out "unexpand" unexpand nonewline -a -t 4

# comm / join / uniq / sort
cmp_out "comm default" comm /dev/null sorted1 sorted2
cmp_out "comm -12" comm /dev/null -12 sorted1 sorted2
cmp_out "comm -23" comm /dev/null -23 sorted1 sorted2
cmp_out "comm -3" comm /dev/null -3 sorted1 sorted2
cmp_out "join default" join /dev/null f1 f2
cmp_out "join -a1 -e -o" join /dev/null -a1 -e NA -o 1.1,1.2,2.2 f1 f2
cmp_out "join -t" join /dev/null -t: f1 f2
cmp_out "uniq default" uniq uniqin
cmp_out_ws "uniq -c" uniq uniqin -c
cmp_out "uniq -d" uniq uniqin -d
cmp_out "uniq -u" uniq uniqin -u
cmp_out "uniq -f" uniq uniqin -f 1
cmp_out "uniq -s" uniq uniqskip -s 2
cmp_out "sort default" sort snums
cmp_out "sort -r" sort snums -r
case $(uname -s 2>/dev/null) in
    NetBSD|OpenBSD) skipped ;;
    *) cmp_out "sort -k2,2n" sort snums -k2,2n ;;
esac
cmp_out "sort -t -k" sort fields -t: -k2,2
cmp_out "sort -u" sort snums -u
cmp_out "sort -f" sort sorted1 -f
cmp_status "sort -c sorted" sort -c sorted1
cmp_status "sort -c unsorted" sort -c snums
cmp_out "sort -m" sort /dev/null -m sorted1 sorted2

# expr / test / true / false / env
cmp_out "expr arith" expr /dev/null 2 + 3 '*' 4
cmp_out "expr compare" expr /dev/null 5 = 5
cmp_status "expr false" expr 1 = 2
cmp_out "expr regex" expr /dev/null abcdef : 'abc'
cmp_out_host_ok "expr substr" expr /dev/null substr abcdef 2 3
cmp_status "test equality" test 1 -eq 1
cmp_status "test inequality" test 1 -eq 2
cmp_status "test file" test -f words
cmp_status "test missing" test -f no_such_file
cmp_status "true" true
cmp_status "false" false
cmp_out "env -i empty" env /dev/null -i
cmp_out "env assignment" env /dev/null -i FOO=bar sh -c 'printf %s "$FOO"'

# checksums / compare / od / dd
cmp_out "cksum words" cksum words
cmp_out "cksum binary" cksum binary
cmp_out "cksum empty" cksum empty
cmp_status "cmp same" cmp -s words words
cmp_status "cmp different" cmp -s words sorted1
od_ref=$(refpath od) || od_ref=
if [ -n "$od_ref" ] && "$od_ref" --version >/dev/null 2>&1; then
    cmp_out "od default" od words
    cmp_out "od chars" od words -c
    cmp_out "od -An -tx1" od binary -An -tx1
    cmp_out "od verbose" od words -v
    cmp_out "od width" od words -w8 -tx1
    cmp_out "od ascii" od words -a
    cmp_out "od -j" od words -j 3
    cmp_out "od offset" od words +4
else
    for _i in 1 2 3 4 5 6 7 8; do skipped; done
fi
cmp_out "dd copy" dd /dev/null if=words bs=3 count=2
cmp_out "dd skip" dd /dev/null if=words bs=2 skip=1 count=3
cmp_out "dd ucase" dd /dev/null if=words conv=ucase
cmp_out "dd swab" dd /dev/null if=words conv=swab
printf 'abcdefgh' > dd_in
printf '0123456789' > dd_ours
cp dd_ours dd_ref
"$BIN/dd" if=dd_in of=dd_ours bs=1 seek=2 count=3 conv=notrunc 2>/dev/null
dd if=dd_in of=dd_ref bs=1 seek=2 count=3 conv=notrunc 2>/dev/null
if cmp -s dd_ours dd_ref; then ok; else bad "dd notrunc file effect"; fi

# printf (portable conversions)
cmp_out "printf string" printf /dev/null '%s:%s\n' a b
cmp_out "printf integers" printf /dev/null '%d %i %u %o %x\n' 42 -5 7 8 255
cmp_out "printf width" printf /dev/null '%-5s|%05d\n' hi 42
cmp_out "printf escapes" printf /dev/null 'a\tb\n'
cmp_out "printf percent" printf /dev/null '%s%%\n' ok
cmp_out "printf %b" printf /dev/null '%b\n' 'a\tb'

# date deterministic timezone fields
TZ=UTC0 "$BIN/date" -u +%z > ours.out; TZ=UTC0 date -u +%z > ref.out
if cmp -s ours.out ref.out; then ok; else bad "date -u +%z"; fi
TZ=EST5 "$BIN/date" +%z > ours.out; TZ=EST5 date +%z > ref.out
if cmp -s ours.out ref.out; then ok; else bad "date TZ +%z"; fi

# uname / id / tty / realpath / readlink
for opt in -s -m -r; do
    if ref=$(refpath uname); then
        "$BIN/uname" $opt > ours.out; "$ref" $opt > ref.out
        if cmp -s ours.out ref.out; then ok; else bad "uname $opt"; fi
    else skipped; fi
done
for opt in -u -g; do
    if ref=$(refpath id); then
        "$BIN/id" $opt > ours.out; "$ref" $opt > ref.out
        if cmp -s ours.out ref.out; then ok; else bad "id $opt"; fi
    else skipped; fi
done
if ref=$(refpath tty); then
    "$BIN/tty" < /dev/null > ours.out 2>/dev/null; os=$?
    "$ref" < /dev/null > ref.out 2>/dev/null; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok; else bad "tty not a terminal"; fi
else skipped; fi
cmp_out "readlink" readlink /dev/null slink
cmp_out "realpath existing" realpath /dev/null words
cmp_status "realpath -e missing" realpath -e no_such_file

# ls / du (simple formats)
for opt in "-1" "-a" "-d" "-F" "-m"; do
    cmp_out "ls $opt" ls /dev/null $opt dir
done
if ref=$(refpath du); then
    "$BIN/du" -sk dir > ours.out; "$ref" -sk dir > ref.out
    if cmp -s ours.out ref.out; then ok; else bad "du -sk"; fi
else skipped; fi

# file operations: cp, mv, ln, rm, mkdir, rmdir, chmod, touch, split
printf 'payload\n' > fs_src
mkdir d_ours d_ref
"$BIN/cp" -p fs_src d_ours/copy 2>/dev/null; os=$?
cp -p fs_src d_ref/copy 2>/dev/null; rs=$?
if [ "$os" = "$rs" ] && cmp -s d_ours/copy d_ref/copy; then ok; else bad "cp -p content"; fi
m_ours=$(ls -ld d_ours/copy | awk '{print $1}'); m_ref=$(ls -ld d_ref/copy | awk '{print $1}')
if [ "$m_ours" = "$m_ref" ]; then ok; else bad "cp -p mode"; fi
printf 'move\n' > d_ours/m; printf 'move\n' > d_ref/m
"$BIN/mv" d_ours/m d_ours/m2; mv d_ref/m d_ref/m2
if [ ! -e d_ours/m ] && [ ! -e d_ref/m ] && cmp -s d_ours/m2 d_ref/m2; then ok; else bad "mv"; fi
"$BIN/ln" -s copy d_ours/sym; ln -s copy d_ref/sym
t_ours=$(ls -l d_ours/sym | awk '{print $NF}'); t_ref=$(ls -l d_ref/sym | awk '{print $NF}')
if [ "$t_ours" = "$t_ref" ]; then ok; else bad "ln -s"; fi
"$BIN/ln" fs_src d_ours/hard; ln fs_src d_ref/hard
if cmp -s d_ours/hard d_ref/hard; then ok; else bad "ln hard"; fi
"$BIN/mkdir" -p d_ours/a/b; mkdir -p d_ref/a/b
if [ -d d_ours/a/b ] && [ -d d_ref/a/b ]; then ok; else bad "mkdir -p"; fi
"$BIN/rmdir" d_ours/a/b; rmdir d_ref/a/b
if [ ! -d d_ours/a/b ] && [ ! -d d_ref/a/b ]; then ok; else bad "rmdir"; fi
"$BIN/chmod" 751 d_ours/copy; chmod 751 d_ref/copy
m_ours=$(ls -ld d_ours/copy | awk '{print $1}'); m_ref=$(ls -ld d_ref/copy | awk '{print $1}')
if [ "$m_ours" = "$m_ref" ]; then ok; else bad "chmod numeric"; fi
"$BIN/chmod" u+w,g-w,o+r d_ours/copy; chmod u+w,g-w,o+r d_ref/copy
m_ours=$(ls -ld d_ours/copy | awk '{print $1}'); m_ref=$(ls -ld d_ref/copy | awk '{print $1}')
if [ "$m_ours" = "$m_ref" ]; then ok; else bad "chmod symbolic"; fi
"$BIN/rm" -rf d_ours/a; rm -rf d_ref/a
if [ ! -e d_ours/a ] && [ ! -e d_ref/a ]; then ok; else bad "rm -rf"; fi
"$BIN/touch" -c d_ours/no_touch; touch -c d_ref/no_touch
if [ ! -e d_ours/no_touch ] && [ ! -e d_ref/no_touch ]; then ok; else bad "touch -c"; fi
"$BIN/split" -l 2 words p_ours-; os=$?
split -l 2 words p_ref- 2>/dev/null; rs=$?
if [ "$os" = "$rs" ] && cmp -s p_ours-aa p_ref-aa && cmp -s p_ours-ab p_ref-ab && [ ! -e p_ours-ac ] && [ ! -e p_ref-ac ]; then
    ok
else
    bad "split -l 2 files"
fi

printf 'differential: passed %d, failed %d, skipped %d\n' "$pass" "$fail" "$skip"
[ "$fail" -eq 0 ]
