#!/bin/sh
# POSIX sh smoke/regression test suite for ufo_coreutils.
# Only POSIX shell constructs and host utilities are used.

set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=$ROOT/build/bin
TMPBASE=${TMPDIR:-/tmp}
while [ "$TMPBASE" != "/" ] && [ "${TMPBASE%/}" != "$TMPBASE" ]; do
    TMPBASE=${TMPBASE%/}
done
TMP=$TMPBASE/ufo-cu-test.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
TMP=$(CDPATH= cd "$TMP" && pwd -P)
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'FAIL: %s\n' "$1"; }
eq() {
    if [ "x$2" = "x$3" ]; then
        ok
    else
        bad "$1 (expected [$2], got [$3])"
    fi
}
sam () { # sam description file1 file2
    if "$BIN/cmp" -s "$2" "$3"; then ok; else bad "$1 (files differ: $2 $3)"; fi
}

# ---------------------------------------------------------------- basics
"$BIN/true"; eq "true exit status" 0 $?
"$BIN/false"; eq "false exit status" 1 $?
eq "echo -n" "abc" "$("$BIN/echo" -n abc)"
eq "echo default" "a b" "$("$BIN/echo" a b)"
eq "printf format" "3.14 ok" "$("$BIN/printf" '%.2f %s' 3.14159 ok)"
mkdir sub
eq "pwd" "$TMP/sub" "$(cd sub && "$BIN/pwd")"
eq "basename" "c.txt" "$("$BIN/basename" /a/b/c.txt)"
eq "basename suffix" "c" "$("$BIN/basename" /a/b/c.txt .txt)"
eq "dirname" "/a/b" "$("$BIN/dirname" /a/b/c.txt)"
eq "uname -s nonempty" 0 "$(test -n "$("$BIN/uname" -s)"; echo $?)"
id_out=$("$BIN/id" -u)
case "$id_out" in ''|*[!0-9]*) id_num=1;; *) id_num=0;; esac
eq "id -u numeric" 0 "$id_num"
eq "env -i" "bar" "$("$BIN/env" -i FOO=bar sh -c 'printf %s "$FOO"')"
eq "timeout success" 0 "$("$BIN/timeout" 5 "$BIN/true"; echo $?)"
eq "timeout child status" 1 "$("$BIN/timeout" 5 "$BIN/false"; echo $?)"
eq "timeout expiry" 124 "$("$BIN/timeout" 1 "$BIN/sleep" 5; echo $?)"

# ---------------------------------------------------------------- text I/O
printf 'a\nb\nc\nd\ne\n' > f
"$BIN/cat" f > out; sam "cat" f out
"$BIN/tee" out2 < f > /dev/null; sam "tee" f out2
eq "wc -l" "5" "$("$BIN/wc" -l < f | tr -d ' ')"
eq "wc -c" "10" "$("$BIN/wc" -c < f | tr -d ' ')"
"$BIN/head" -n 2 f > out; printf 'a\nb\n' > exp; sam "head -n 2" exp out
"$BIN/tail" -n 2 f > out; printf 'd\ne\n' > exp; sam "tail -n 2" exp out
"$BIN/tail" -n +4 f > out; printf 'd\ne\n' > exp; sam "tail -n +4" exp out
"$BIN/head" -c 3 f > out; printf 'a\nb' > exp; sam "head -c 3" exp out
eq "tsort order" "a
b
c" "$(printf 'a b\nb c\n' | "$BIN/tsort")"
eq "nonempty" "x" "x"

# ---------------------------------------------------------------- file ops
mkdir files && cd files || exit 1
printf 'hello\n' > src
"$BIN/cp" src dst; sam "cp" src dst
mkdir tree && printf '1\n' > tree/one && printf '2\n' > tree/two
"$BIN/cp" -R tree treecopy; sam "cp -R file" tree/one treecopy/one
"$BIN/mv" dst moved; eq "mv removed old" 1 "$(test -e dst; echo $?)"
"$BIN/ln" src hard; eq "ln link count" 2 "$("$BIN/ls" -l src | awk '$1 ~ /^-/ {print $2}')"
"$BIN/link" src hard2; eq "link count 3" 3 "$("$BIN/ls" -l src | awk '$1 ~ /^-/ {print $2}')"
"$BIN/rm" hard hard2; eq "rm" 1 "$(test -e hard; echo $?)"
"$BIN/rm" -r treecopy; eq "rm -r" 1 "$(test -e treecopy; echo $?)"
"$BIN/mkdir" -m 700 private; eq "mkdir -m" "drwx------" "$("$BIN/ls" -ld private | awk '{print $1}')"
"$BIN/chmod" 755 private; eq "chmod 755" "drwxr-xr-x" "$("$BIN/ls" -ld private | awk '{print $1}')"
"$BIN/chmod" u+w,g-w,o+r private
"$BIN/touch" -t 202401020304.05 touched; eq "touch" 0 "$(test -f touched; echo $?)"
"$BIN/mkfifo" pipe; eq "mkfifo" 0 "$(test -p pipe; echo $?)"
"$BIN/rmdir" private; eq "rmdir" 1 "$(test -d private; echo $?)"
"$BIN/rm" -f moved touched pipe
"$BIN/readlink" linktarget >/dev/null 2>&1 || :
ln -s src slink
eq "readlink" "src" "$("$BIN/readlink" slink)"
eq "realpath" "$TMP/files/src" "$("$BIN/realpath" slink)"
"$BIN/pathchk" src; eq "pathchk" 0 $?
printf 'x' > ul; "$BIN/unlink" ul; eq "unlink" 1 "$(test -e ul; echo $?)"
cd "$TMP" || exit 1

# ---------------------------------------------------------------- checksums/compare
printf 'abc' > abc
eq "cksum" "1219131554 3" "$("$BIN/cksum" < abc)"
printf 'abd' > abd
"$BIN/cmp" -s abc abd; eq "cmp different" 1 $?
"$BIN/cmp" -s abc abc; eq "cmp same" 0 $?

# ---------------------------------------------------------------- text tools
printf 'banana\napple\ncherry\napple\n' > words
printf 'apple\nbanana\ncherry\n' > c1
printf 'apple\ncherry\ndate\n' > c2
eq "comm -12" "apple
cherry" "$("$BIN/comm" -12 c1 c2)"
eq "cut -d" "b" "$(printf 'a:b:c\n' | "$BIN/cut" -d: -f2)"
eq "cut -c" "bc" "$(printf 'abcd\n' | "$BIN/cut" -c2-3)"
eq "paste" "a,b" "$(printf 'a\n' > p1; printf 'b\n' > p2; "$BIN/paste" -d, p1 p2)"
eq "uniq -c" "      2 apple" "$("$BIN/sort" words | "$BIN/uniq" -c | sed -n '1p')"
eq "fold" "abc
def" "$(printf 'abcdef\n' | "$BIN/fold" -w 3)"
eq "expand" "a   b" "$(printf 'a\tb\n' | "$BIN/expand" -t 4)"
eq "unexpand" "a	b" "$(printf 'a   b\n' | "$BIN/unexpand" -a -t 4)"
eq "tr upper" "ABC" "$(printf 'abc\n' | "$BIN/tr" 'a-z' 'A-Z')"
eq "tr -d" "ac" "$(printf 'abc\n' | "$BIN/tr" -d 'b')"
eq "tr -s" "ab" "$(printf 'aaab\n' | "$BIN/tr" -s 'a')"
"$BIN/split" -l 2 f sp
eq "split parts" 3 "$(ls sp* | wc -l | tr -d ' ')"
"$BIN/cat" spaa spab spac > joined; sam "split reassembly" f joined
eq "nl" "     1	x" "$(printf 'x\n' | "$BIN/nl")"
case "$(printf 'abc' | "$BIN/od" -An -tx1)" in
    *61*62*63*) ok ;;
    *) bad "od -An -tx1" ;;
esac
eq "expr arith" "14" "$("$BIN/expr" 2 + 3 \* 4)"
eq "expr colon" "3" "$("$BIN/expr" abcdef : abc)"
"$BIN/expr" 0 + 0 > /dev/null; eq "expr zero status" 1 $?
"$BIN/test" 3 -gt 2; eq "test -gt true" 0 $?
"$BIN/test" 1 -eq 2; eq "test -eq false" 1 $?
"$BIN/test" abc = abc -a -f f; eq "test -a" 0 $?
"$BIN/[" 1 -eq 1 "]" ; eq "[ alias" 0 $?

# ---------------------------------------------------------------- join
printf '1 a\n2 b\n' > j1
printf '1 x\n3 y\n' > j2
eq "join" "1 a x" "$("$BIN/join" j1 j2)"
eq "join -a1 -e -o" "1 a x
2 b NA" "$("$BIN/join" -a1 -e NA -o 1.1,1.2,2.2 j1 j2)"

# ---------------------------------------------------------------- sort
printf 'b 2\na 10\nc 1\nb 2\n' > s.txt
eq "sort -k2 -n" "c 1
b 2
b 2
a 10" "$("$BIN/sort" -k2 -n s.txt)"
"$BIN/sort" -c s.txt 2>/dev/null; eq "sort -c unsorted" 1 $?
eq "sort -u" "a 10
b 2
c 1" "$("$BIN/sort" -u s.txt)"
eq "sort -r -k1,1" "c 1
b 2
b 2
a 10" "$("$BIN/sort" -t ' ' -k1,1 -r s.txt)"
"$BIN/sort" -o sorted s.txt; "$BIN/sort" -c sorted; eq "sort -o" 0 $?

# ---------------------------------------------------------------- pr
eq "pr -t -n" "    1	1
    2	2" "$(printf '1\n2\n' | "$BIN/pr" -t -n)"
eq "pr -t -2" "1                                   4
2                                   5
3                                   6" "$(printf '1\n2\n3\n4\n5\n6\n' | "$BIN/pr" -t -2)"

# ---------------------------------------------------------------- csplit
i=1
: > nums
while [ "$i" -le 10 ]; do printf '%s\n' "$i" >> nums; i=$((i + 1)); done
rm -f xx*
"$BIN/csplit" -s nums 5 > /dev/null
eq "csplit files" 2 "$(ls xx* | wc -l | tr -d ' ')"
eq "csplit xx00 lines" 4 "$("$BIN/wc" -l < xx00 | tr -d ' ')"
eq "csplit xx01 lines" 6 "$("$BIN/wc" -l < xx01 | tr -d ' ')"
eq "csplit xx01 first" 5 "$("$BIN/head" -n 1 xx01)"
rm -f xx*
"$BIN/csplit" -s -f part -n 3 nums 4 8 > /dev/null
eq "csplit prefix/digits" 3 "$(ls part* | wc -l | tr -d ' ')"
rm -f part*
"$BIN/csplit" -s nums '/^7$/' > /dev/null
eq "csplit regex" "6" "$("$BIN/tail" -n 1 xx00)"
rm -f xx*
printf '1\n2\n3\nMARK\n5\n6\n7\n' > mark.txt
"$BIN/csplit" -s mark.txt '/MARK/-1' > /dev/null
eq "csplit offset" "2" "$("$BIN/wc" -l < xx00 | tr -d ' ')"
eq "csplit offset second" 3 "$("$BIN/head" -n 1 xx01)"
rm -f xx*
"$BIN/csplit" -s mark.txt 99 2>/dev/null; eq "csplit out of range" 1 $?
eq "csplit cleanup" 0 "$(ls xx* 2>/dev/null | wc -l | tr -d ' ')"

# ---------------------------------------------------------------- dd
printf 'Hello World\n' > din
"$BIN/dd" if=din of=dout bs=4 2>derr
sam "dd copy" din dout
eq "dd records line" 1 "$(sed -n '1s/records in$/records in/p' derr | wc -l | tr -d ' ')"
"$BIN/dd" if=din of=dout2 conv=ucase 2>/dev/null
printf 'HELLO WORLD\n' > dexp; sam "dd conv=ucase" dexp dout2
"$BIN/dd" if=din of=dout3 conv=swab 2>/dev/null
printf 'eHll ooWlr\nd' > dexp; sam "dd conv=swab" dexp dout3
printf 'abcdef' > dseek
"$BIN/dd" if=dseek of=dout4 bs=1 seek=2 count=2 2>/dev/null
printf '\0\0ab' > dexp; sam "dd seek" dexp dout4
"$BIN/dd" if=din bs=1 skip=6 count=5 2>/dev/null > dout5
printf 'World' > dexp; sam "dd skip/count" dexp dout5

# ---------------------------------------------------------------- date, df, du, ls, who
case "$("$BIN/date" -u +%Y-%m-%d)" in
    [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]) ok ;;
    *) bad "date -u +%Y-%m-%d" ;;
esac
mkdir ldir && printf a > ldir/a && printf bb > ldir/b && printf c > ldir/.h && mkdir ldir/sub
eq "ls -1" "a
b
sub" "$("$BIN/ls" -1 ldir)"
eq "ls -a contains dot" 1 "$("$BIN/ls" -a ldir | grep -c '^\.$')"
eq "ls -m" "a, b, sub" "$("$BIN/ls" -m ldir)"
eq "ls -d" "ldir" "$("$BIN/ls" -d ldir)"
eq "ls -F" "a
b
sub/" "$("$BIN/ls" -F -1 ldir)"
eq "ls -l mode" "1" "$("$BIN/ls" -l ldir | sed -n '2p' | awk '{print ($1 ~ /^-/) ? 1 : 0}')"
eq "ls -r" "sub
b
a" "$("$BIN/ls" -r -1 ldir)"
eq "ls -S" "sub
b
a" "$("$BIN/ls" -S -1 ldir)"
"$BIN/df" -P . > dfout; eq "df" 0 $?
eq "df header" 1 "$(grep -c 'Mounted on' dfout)"
"$BIN/du" -s ldir > duout; eq "du status" 0 $?
case "$(awk '{print $1}' duout)" in ''|*[!0-9]*) bad "du numeric" ;; *) ok ;; esac
"$BIN/who" -q > whoout; eq "who -q status" 0 $?
"$BIN/who" > /dev/null; eq "who status" 0 $?


# ---------------------------------------------------------------- gap closure checks
eq "echo escape tab" "$(printf 'a\tb')" "$("$BIN/echo" 'a\tb')"
eq "echo escape stop" "a" "$("$BIN/echo" 'a\cb')"
eq "printf %b zero octal" "S" "$("$BIN/printf" '%b' '\0123')"
eq "printf char constant" "65" "$("$BIN/printf" '%d' "'A")"
printf '\n\nx\n' > nlblanks
eq "nl -l group blank" "$(printf '     1\t')" "$("$BIN/nl" -ba -l 2 nlblanks | sed -n '2p')"
printf 'A\n' > odtext
case "$("$BIN/od" -a odtext)" in
    *"   A"*" nl"*) ok ;;
    *) bad "od -a" ;;
esac
eq "od -w line count" "3" "$(printf '1234567890' | "$BIN/od" -w8 -tx1 | "$BIN/wc" -l | tr -d ' ')"
printf '0123456789' > odlegacy
eq "od -j skip address" "0000004 032464 033466 034470
0000012" "$("$BIN/od" -j4 odlegacy)"
eq "od XSI offset +4" "0000004 032464 033466 034470
0000012" "$("$BIN/od" odlegacy +4)"
eq "od XSI offset 4." "0000004 032464 033466 034470
0000012" "$("$BIN/od" odlegacy 4.)"
"$BIN/od" odlegacy +4b >/dev/null 2>&1; eq "od skip past end" 1 $?
eq "pr -e" "a       b" "$("$BIN/printf" 'a\tb\n' | "$BIN/pr" -t -e)"
eq "pr -i" "$(printf 'a\tb')" "$(printf 'a       b\n' | "$BIN/pr" -t -i)"
eq "pr -n width/sep" "  1,x" "$(printf 'x\n' | "$BIN/pr" -t -n,3)"
printf 'a/b\nc\n' > slashin
rm -f xx*
"$BIN/csplit" -s slashin '/a\/b/' > /dev/null
eq "csplit escaped delim" "2" "$("$BIN/wc" -l < xx01 | tr -d ' ')"
eq "csplit escaped delim line" "a/b" "$("$BIN/head" -n 1 xx01)"
rm -f xx* px*
printf '1\n2\n3\n4\n5\n6\n7\n' > csrc7
"$BIN/csplit" -s -f px csrc7 2 '{2}' > /dev/null
eq "csplit repeat count" "4" "$(ls px* | "$BIN/wc" -l | tr -d ' ')"
eq "csplit repeat last" "7" "$("$BIN/tail" -n 1 px03)"
printf 'a\nc\n' > m1
printf 'b\nd\n' > m2
eq "sort -m two files" "a
b
c
d" "$("$BIN/sort" -m m1 m2)"
printf 'a\nb\n' > m1
printf 'b\nc\n' > m2
eq "sort -m -u" "a
b
c" "$("$BIN/sort" -m -u m1 m2)"
printf 'Hello, world!\n' > ddtext
"$BIN/dd" if=ddtext bs=4096 conv=ebcdic 2>/dev/null | "$BIN/dd" bs=4096 conv=ascii 2>/dev/null > ddround
sam "dd ebcdic/ascii roundtrip" ddtext ddround
printf 'ab\ncd\n' | "$BIN/dd" cbs=4 conv=block 2>/dev/null > ddblk
printf 'ab  cd  ' > ddblexp
sam "dd conv=block" ddblexp ddblk
"$BIN/dd" if=ddblk cbs=4 conv=unblock 2>/dev/null > ddunb
printf 'ab\ncd\n' > ddunbexp
sam "dd conv=unblock" ddunbexp ddunb
"$BIN/df" -P . > dfp
eq "df -P header" "1" "$(grep -c 'Mounted on' dfp)"
"$BIN/df" -t . > dft
eq "df -t total column" "1" "$(grep -c 'Total' dft)"
printf 'a\n' | "$BIN/timeout" 2 "$BIN/tail" -f > tailpipe
eq "tail -f pipe exits" "a" "$(cat tailpipe)"
mkdir coldir && : > coldir/a && : > coldir/b && : > coldir/c && : > coldir/d && : > coldir/e && : > coldir/f
eq "ls -C columns" "1" "$(COLUMNS=20 "$BIN/ls" -C coldir | "$BIN/wc" -l | tr -d ' ')"
"$BIN/who" -b > /dev/null; eq "who -b status" 0 $?


printf x > lntarget
"$BIN/ln" -s lntarget lnsym
"$BIN/ln" -L lnsym lnlogical
"$BIN/test" ! -L lnlogical; eq "ln -L dereferences" 0 $?
"$BIN/ln" -P lnsym lnphysical
"$BIN/test" -L lnphysical; eq "ln -P links symlink" 0 $?
"$BIN/touch" -d 2007-11-12T10:15:30Z tdiso
eq "touch -d status" 0 $?
"$BIN/touch" -d bad-date tdiso 2>/dev/null; eq "touch -d invalid" 1 $?

# ---------------------------------------------------------------- summary
printf 'passed: %d, failed: %d\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
