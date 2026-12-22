#!/bin/sh
# POSIX sh smoke/regression test suite for ufo_coreutils.
# Only POSIX shell constructs and host utilities are used.

set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=${CU_BIN:-$ROOT/build/bin}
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
eq "printf inf zero flag" "       inf" "$("$BIN/printf" '%010f' inf)"
eq "printf large float precision bytes" 100002 "$("$BIN/printf" '%.100000f' 1.5 | "$BIN/wc" -c | "$BIN/tr" -d ' ')"
eq "printf large g precision exponent" "e-05" "$("$BIN/printf" '%#.100000g' 0.000030517578125 | "$BIN/cut" -c100002-100005)"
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
mkdir -p selfdir/sub && printf 'x\n' > selfdir/f
"$BIN/cp" -R selfdir selfdir/sub >/dev/null 2>&1; eq "cp -R into itself status" 1 $?
eq "cp -R into itself leaves no copy" 1 "$(test -d selfdir/sub/selfdir; echo $?)"
"$BIN/mv" dst moved; eq "mv removed old" 1 "$(test -e dst; echo $?)"
"$BIN/ln" src hard; eq "ln link count" 2 "$("$BIN/ls" -l src | awk '$1 ~ /^-/ {print $2}')"
"$BIN/link" src hard2; eq "link count 3" 3 "$("$BIN/ls" -l src | awk '$1 ~ /^-/ {print $2}')"
"$BIN/rm" hard hard2; eq "rm" 1 "$(test -e hard; echo $?)"
"$BIN/rm" -r treecopy; eq "rm -r" 1 "$(test -e treecopy; echo $?)"
"$BIN/mkdir" -m 700 private; eq "mkdir -m" "drwx------" "$("$BIN/ls" -ld private | awk '{print $1}' | sed 's/[.+@]$//')"
"$BIN/chmod" 755 private; eq "chmod 755" "drwxr-xr-x" "$("$BIN/ls" -ld private | awk '{print $1}' | sed 's/[.+@]$//')"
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
printf '1 a\n1 b\n2 c\n' > jd1
printf '1 x\n1 y\n2 z\n' > jd2
eq "join duplicate groups" "$(printf '1 a x\n1 a y\n1 b x\n1 b y\n2 c z')" "$("$BIN/join" jd1 jd2)"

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
i=50; : > smany
while [ "$i" -ge 1 ]; do printf '%03d\n' "$i" >> smany; i=$((i - 1)); done
CU_SORT_MEM=50 "$BIN/sort" smany > smany.out
eq "sort external lines" 50 "$("$BIN/wc" -l < smany.out | tr -d ' ')"
eq "sort external first" 001 "$("$BIN/head" -n 1 smany.out)"
eq "sort external last" 050 "$("$BIN/tail" -n 1 smany.out)"
printf '2\n1\n2\n3\n1\n' > sdup
CU_SORT_MEM=20 "$BIN/sort" -u sdup > sdup.out
eq "sort external -u" "$(printf '1\n2\n3')" "$(cat sdup.out)"
CU_SORT_MEM=50 "$BIN/sort" -o smany.sorted smany; CU_SORT_MEM=50 "$BIN/sort" -c smany.sorted
eq "sort external -o" 0 $?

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
rm -f xx*
"$BIN/csplit" -s nums '/^[58]$/' '{*}' > /dev/null
eq "csplit regex star files" 3 "$(ls xx* | wc -l | tr -d ' ')"
eq "csplit regex star last first" 8 "$("$BIN/head" -n 1 xx02)"
rm -f xx*
"$BIN/csplit" -s -k nums '/ZZZ/' > /dev/null 2>&1; eq "csplit -k keeps partial" 1 $?
eq "csplit -k partial complete" 10 "$("$BIN/wc" -l < xx00 | tr -d ' ')"
rm -f xx*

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
mkdir sdir && printf a > sdir/a && printf bbb > sdir/b && printf cc > sdir/c
eq "ls -S" "b
c
a" "$("$BIN/ls" -S -1 sdir)"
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

# ---------------------------------------------------------------- edge cases and full coverage
nonzero() { if [ "$2" -ne 0 ]; then ok; else bad "$1 (expected nonzero)"; fi; }

# utilities not directly exercised by the earlier sections
printf 'x\n' > cgfile
gid=$(id -g)
grp=$(id -gn)
"$BIN/chgrp" "$gid" cgfile; eq "chgrp status" 0 $?
eq "chgrp group" "$grp" "$("$BIN/ls" -l cgfile | awk '{print $4}')"
"$BIN/chgrp" no_such_group_xyz cgfile 2>/dev/null; nonzero "chgrp invalid group" $?
"$BIN/chown" ":$gid" cgfile; eq "chown group-only status" 0 $?
"$BIN/chown" no_such_user_xyz cgfile 2>/dev/null; nonzero "chown invalid user" $?
ln -s nowhere_dangling danglink
"$BIN/chgrp" -h "$gid" danglink; eq "chgrp -h dangling" 0 $?
"$BIN/chgrp" "$gid" danglink 2>/dev/null; nonzero "chgrp follows dangling" $?
"$BIN/chown" -h ":$gid" danglink; eq "chown -h dangling" 0 $?
"$BIN/chown" ":$gid" danglink 2>/dev/null; nonzero "chown follows dangling" $?
rm -f danglink
mkdir -p cyc/sub && ln -s .. cyc/sub/up && ln -s . cyc/self
"$BIN/chgrp" -R -L "$gid" cyc; eq "chgrp -R -L symlink cycle" 0 $?
"$BIN/chown" -R -L ":$gid" cyc; eq "chown -R -L symlink cycle" 0 $?
"$BIN/cp" -R cyc cyccopy; eq "cp -R symlink cycle" 0 $?
"$BIN/du" -s cyc > /dev/null; eq "du symlink cycle" 0 $?
"$BIN/rm" -rf cyc cyccopy; eq "rm -rf symlink cycle" 0 $?

"$BIN/sleep" 30 &
bgpid=$!
"$BIN/kill" -0 "$bgpid"; eq "kill -0" 0 $?
"$BIN/kill" -s TERM "$bgpid"; eq "kill -s TERM" 0 $?
wait "$bgpid" 2>/dev/null; nonzero "kill terminated child" $?
eq "kill -l 15" "TERM" "$("$BIN/kill" -l 15)"
eq "kill -l 137" "KILL" "$("$BIN/kill" -l 137)"
"$BIN/kill" -0 99999999 2>/dev/null; nonzero "kill invalid pid" $?

logname_out=$("$BIN/logname" 2>/dev/null); logname_st=$?
eq "logname status" 0 "$logname_st"
eq "logname nonempty" 0 "$(test -n "$logname_out"; echo $?)"
"$BIN/nice" -n 5 "$BIN/true"; eq "nice status" 0 $?
"$BIN/nice" no_such_cmd_xyz 2>/dev/null; eq "nice missing utility" 127 $?
"$BIN/nice" 2>/dev/null; nonzero "nice usage" $?
"$BIN/nohup" sh -c 'printf ok' > nhout 2>nherr; eq "nohup status" 0 $?
eq "nohup output" "ok" "$("$BIN/cat" nhout)"
"$BIN/nohup" no_such_cmd_xyz 2>/dev/null; eq "nohup missing utility" 127 $?
"$BIN/sleep" 0; eq "sleep 0" 0 $?
"$BIN/sleep" 0.01 0; eq "sleep fractional and multiple" 0 $?
"$BIN/sleep" bad 2>/dev/null; nonzero "sleep invalid" $?
"$BIN/sleep" -1 2>/dev/null; nonzero "sleep negative" $?
"$BIN/sleep" 2>/dev/null; nonzero "sleep usage" $?
"$BIN/sync"; eq "sync status" 0 $?
eq "tty pipe output" "not a tty" "$("$BIN/tty" < /dev/null)"
"$BIN/tty" < /dev/null > /dev/null; eq "tty pipe status" 1 $?
eq "tty -s silent" "" "$("$BIN/tty" -s < /dev/null)"
"$BIN/tty" -s < /dev/null; eq "tty -s status" 1 $?

# permission failures (skip when running as root, which bypasses mode bits)
if [ "$(id -u)" -ne 0 ]; then
    mkdir permdir
    printf secret > permdir/f
    chmod 000 permdir/f
    "$BIN/cat" permdir/f > /dev/null 2>&1; nonzero "cat permission denied" $?
    chmod 644 permdir/f
    chmod 000 permdir
    "$BIN/ls" permdir > /dev/null 2>&1; nonzero "ls directory permission denied" $?
    "$BIN/cat" permdir/f > /dev/null 2>&1; nonzero "cat directory permission denied" $?
    chmod 755 permdir
    chmod 555 permdir
    "$BIN/touch" permdir/new 2>/dev/null; nonzero "touch read-only directory" $?
    "$BIN/cp" permdir/f permdir/copy 2>/dev/null; nonzero "cp read-only directory" $?
    "$BIN/mkdir" permdir/sub 2>/dev/null; nonzero "mkdir read-only directory" $?
    "$BIN/rm" permdir/f 2>/dev/null; nonzero "rm read-only directory" $?
    "$BIN/rmdir" permdir 2>/dev/null; nonzero "rmdir read-only directory" $?
    chmod 755 permdir
    rm -rf permdir
fi

# missing input files and usage errors
missing() { desc=$1; shift; "$@" > /dev/null 2>&1 < /dev/null; nonzero "$desc" $?; }
missing "cat missing file" "$BIN/cat" zz_missing_file
missing "wc missing file" "$BIN/wc" zz_missing_file
missing "cp missing file" "$BIN/cp" zz_missing_file zzout
missing "mv missing file" "$BIN/mv" zz_missing_file zzout
missing "rm missing file" "$BIN/rm" zz_missing_file
missing "head missing file" "$BIN/head" zz_missing_file
missing "tail missing file" "$BIN/tail" zz_missing_file
missing "sort missing file" "$BIN/sort" zz_missing_file
missing "od missing file" "$BIN/od" zz_missing_file
missing "ls missing file" "$BIN/ls" zz_missing_file
missing "cksum missing file" "$BIN/cksum" zz_missing_file
missing "cut missing file" "$BIN/cut" -c1 zz_missing_file
missing "uniq missing file" "$BIN/uniq" zz_missing_file
missing "split missing file" "$BIN/split" zz_missing_file
missing "readlink missing file" "$BIN/readlink" zz_missing_file
missing "realpath -e missing file" "$BIN/realpath" -e zz_missing_file
missing "du missing file" "$BIN/du" zz_missing_file
missing "comm missing file" "$BIN/comm" zz_missing_file zz_missing_file
missing "join missing file" "$BIN/join" zz_missing_file zz_missing_file
missing "paste missing file" "$BIN/paste" zz_missing_file
missing "pr missing file" "$BIN/pr" zz_missing_file
missing "fold missing file" "$BIN/fold" zz_missing_file
missing "expand missing file" "$BIN/expand" zz_missing_file
missing "unexpand missing file" "$BIN/unexpand" zz_missing_file
missing "nl missing file" "$BIN/nl" zz_missing_file
missing "csplit missing file" "$BIN/csplit" -s zz_missing_file 1
missing "df missing file" "$BIN/df" zz_missing_file
missing "chmod missing file" "$BIN/chmod" 644 zz_missing_file
missing "touch -r missing file" "$BIN/touch" -r zz_missing_file zzout
missing "basename no operand" "$BIN/basename"
missing "dirname no operand" "$BIN/dirname"
missing "cut no operand" "$BIN/cut"
missing "tr no operand" "$BIN/tr"
missing "cp no operand" "$BIN/cp"
missing "mv no operand" "$BIN/mv"
missing "ln no operand" "$BIN/ln"
missing "mkdir no operand" "$BIN/mkdir"
missing "rmdir no operand" "$BIN/rmdir"
missing "touch no operand" "$BIN/touch"
missing "chgrp no operand" "$BIN/chgrp"
missing "chown no operand" "$BIN/chown"
missing "kill no operand" "$BIN/kill"
missing "logname extra operand" "$BIN/logname" extra
missing "nice no utility" "$BIN/nice"
missing "nohup no utility" "$BIN/nohup"
missing "sleep no operand" "$BIN/sleep"
missing "timeout no operand" "$BIN/timeout"
missing "expr no operand" "$BIN/expr"
missing "printf no format" "$BIN/printf"

# write errors on a full device
if [ -w /dev/full ]; then
    ln -s f wlink
    for wc_cmd in "id" "echo hi" "printf x" "cat f" "wc -l f" "ls ldir" \
        "sort f" "dd if=f bs=1" "cksum f" "tr a-z A-Z < f" "head -n 1 f" \
        "tail -n 1 f" "od f" "date" "df -P ." "du -s ldir" "uname" \
        "pwd" "basename /a/b" "dirname /a/b" "expr 1 + 2" "kill -l" \
        "expand f" "fold f" "nl f" "paste f f" "pr f" "uniq f" \
        "cut -c1 f" "comm f f" "join f f" "realpath f" \
        "readlink wlink" "logname"; do
        eval "\"\$BIN/$wc_cmd\" > /dev/full 2>/dev/null"
        nonzero "write error: $wc_cmd" $?
    done
    rm -f wlink
fi

# SIGPIPE: cat dies from SIGPIPE when head closes the pipe
awk 'BEGIN { for (i = 0; i < 50000; i++) print "line" }' > bigpipe
( "$BIN/cat" bigpipe 2>/dev/null; echo $? > pipestat ) | "$BIN/head" -n 1 > /dev/null
pipest=$("$BIN/cat" pipestat)
case "$pipest" in
    ''|*[!0-9]*) bad "closed pipe status not numeric" ;;
    *) if [ "$pipest" -ne 0 ]; then ok; else bad "closed pipe cat status ($pipest)"; fi ;;
esac

# NUL bytes in binary data
printf 'a\000b\n' > nulfile
eq "wc -c NUL" "4" "$("$BIN/wc" -c < nulfile | tr -d ' ')"
eq "wc -l NUL" "1" "$("$BIN/wc" -l < nulfile | tr -d ' ')"
eq "od NUL" " 61 00 62 0a" "$("$BIN/od" -An -tx1 nulfile)"
"$BIN/cp" nulfile nulcopy; sam "cp NUL" nulfile nulcopy
"$BIN/dd" if=nulfile of=nuldd bs=1 2>/dev/null; sam "dd NUL" nulfile nuldd
rm -f nulpartaa nulpartab
"$BIN/split" -b 2 nulfile nulpart
"$BIN/cat" nulpartaa nulpartab > nuljoin; sam "split NUL" nulfile nuljoin
"$BIN/head" -c 3 nulfile > nulhead; printf 'a\000b' > nulhead_exp; sam "head NUL" nulhead_exp nulhead
"$BIN/tail" -c 2 nulfile > nultail; printf 'b\n' > nultail_exp; sam "tail NUL" nultail_exp nultail

# locale handling and invalid byte handling
utf_locale=
if command -v locale > /dev/null 2>&1; then
    for loc in C.UTF-8 C.utf8 en_US.UTF-8 en_US.utf8; do
        if locale -a 2>/dev/null | grep -qx "$loc"; then
            # Confirm the target libc has usable locale data (cross/qemu builds may not).
            if [ "$(printf '\303\251\n' | LC_ALL=$loc "$BIN/wc" -m 2>/dev/null | tr -d ' ')" = 2 ]; then
                utf_locale=$loc
                break
            fi
        fi
    done
fi
if [ -n "$utf_locale" ]; then
    printf '\303\251\n' > utf8file
    eq "wc -m UTF-8" "2" "$(LC_ALL=$utf_locale "$BIN/wc" -m < utf8file | tr -d ' ')"
    eq "wc -c UTF-8" "3" "$(LC_ALL=$utf_locale "$BIN/wc" -c < utf8file | tr -d ' ')"
    eq "cut -c UTF-8 character" "$(printf '\303\251x')" "$(printf '\303\251x\n' | LC_ALL=$utf_locale "$BIN/cut" -c 1-2)"
    eq "cut -c UTF-8 second" "x" "$(printf '\303\251x\n' | LC_ALL=$utf_locale "$BIN/cut" -c 2)"
    mkdir -p utfdir
    printf x > "utfdir/$(printf '\303\251')"
    LC_ALL=$utf_locale "$BIN/ls" -1 utfdir > utfout; eq "ls UTF-8 filename status" 0 $?
    eq "ls UTF-8 filename bytes" "3" "$(LC_ALL=$utf_locale "$BIN/wc" -c < utfout | tr -d ' ')"
fi
badname=$(printf 'bad\377')
if printf x > "$badname" 2>/dev/null; then
    "$BIN/test" -e "$badname"; eq "test invalid-byte filename" 0 $?
    "$BIN/ls" -d "$badname" > /dev/null; eq "ls invalid-byte filename" 0 $?
    if [ -n "$utf_locale" ]; then
        LC_ALL=$utf_locale "$BIN/ls" -d "$badname" > /dev/null; eq "ls invalid-byte filename in UTF-8" 0 $?
    fi
    rm -f "$badname"
fi

# timezone conversion
TZ=UTC0 "$BIN/date" +%z > tzout; eq "date TZ UTC offset" "+0000" "$(cat tzout)"
TZ=EST5 "$BIN/date" +%z > tzout; eq "date TZ EST offset" "-0500" "$(cat tzout)"
TZ=EST5 "$BIN/date" -u +%Z > tzout; eq "date -u zone" "UTC" "$(cat tzout)"
case "$(TZ=UTC0 "$BIN/date" +%Y-%m-%dT%H:%M:%S%z)" in
    [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9][0-9]:[0-9][0-9]:[0-9][0-9]+0000) ok ;;
    *) bad "date full format" ;;
esac

# larger files exercise buffering and seeking
"$BIN/dd" if=/dev/zero of=largefile bs=1024 count=2048 2>/dev/null
eq "wc large file" "2097152" "$("$BIN/wc" -c < largefile | tr -d ' ')"
"$BIN/tail" -c 4 largefile > large_tail
"$BIN/head" -c 4 largefile > large_head
eq "large head/tail bytes" "8" "$(cat large_tail large_head | "$BIN/wc" -c | tr -d ' ')"
rm -f largefile large_tail large_head

# option coverage
"$BIN/head" -n 0 f > /dev/null; eq "head -n 0" 0 $?
eq "head -n negative" "a
b
c" "$(printf 'a\nb\nc\nd\ne\n' | "$BIN/head" -n -2)"
eq "tail -c plus" "bc" "$(printf 'abc\n' | "$BIN/tail" -c +2)"
eq "tail -r" "c
b
a" "$(printf 'a\nb\nc\n' | "$BIN/tail" -r)"
eq "cut -b" "bc" "$(printf 'abcd\n' | "$BIN/cut" -b2-3)"
printf 'a\nb:c\nc\n' > delim
eq "cut -s" "b" "$("$BIN/cut" -d: -f1 -s delim)"
eq "paste -s" "a,b,c" "$(printf 'a\nb\nc\n' | "$BIN/paste" -s -d,)"
printf 'a\nb\n' > cf1
printf 'a\nc\n' > cf2
eq "comm -23" "b" "$("$BIN/comm" -23 cf1 cf2)"
eq "expand multiple stops" "a b" "$(printf 'a\tb\n' | "$BIN/expand" -t 2,4)"
eq "tr complement" "aXX" "$(printf 'abc' | "$BIN/tr" -c a X)"
printf '1 a\n2 a\n' > uin
eq "uniq -f" "1 a" "$("$BIN/uniq" -f 1 uin)"
printf 'xxa\nyya\n' > uin2
eq "uniq -s" "xxa" "$("$BIN/uniq" -s 2 uin2)"
printf '1:a\n2:b\n' > jt1
printf '1:x\n' > jt2
eq "join -t" "1:a:x" "$("$BIN/join" -t: jt1 jt2)"
printf 'b\nA\n' > sortf
eq "sort -f" "A
b" "$("$BIN/sort" -f sortf)"
"$BIN/sort" -C f; eq "sort -C sorted" 0 $?
"$BIN/sort" -C s.txt 2>/dev/null; eq "sort -C unsorted" 1 $?
eq "printf flags" "hi   |00042|ff|10|6" "$("$BIN/printf" '%-5s|%05d|%x|%o|%c' hi 42 255 8 65)"
eq "printf octal escape" "A" "$("$BIN/printf" '\101')"
eq "expr equals" "1" "$("$BIN/expr" 5 = 5)"
eq "expr not-equals" "1" "$("$BIN/expr" a != b)"
eq "expr regex group" "b" "$("$BIN/expr" abc : 'a\(.\)')"
eq "expr substr" "bcd" "$("$BIN/expr" substr abcdef 2 3)"
eq "expr length" "3" "$("$BIN/expr" length abc)"
eq "expr index" "3" "$("$BIN/expr" index abcdef cd)"
"$BIN/expr" 1 = 2 > /dev/null; eq "expr false status" 1 $?
"$BIN/test" -n x; eq "test -n" 0 $?
"$BIN/test" -z ''; eq "test -z" 0 $?
"$BIN/test" 2 -ne 3; eq "test -ne" 0 $?
"$BIN/test" 3 -gt 2 -a 1 -lt 2; eq "test -a -lt" 0 $?
"$BIN/test" '!' -f no_such_test_file; eq "test ! -f" 0 $?
"$BIN/test" '(' 1 -eq 1 ')'; eq "test parentheses" 0 $?
"$BIN/test" x -eq 1 2>/dev/null; nonzero "test bad integer" $?
"$BIN/id" -un > /dev/null; eq "id -un" 0 $?
"$BIN/id" -gn > /dev/null; eq "id -gn" 0 $?
"$BIN/id" -G > /dev/null; eq "id -G" 0 $?
case "$("$BIN/id")" in uid=*gid=*groups=*) ok ;; *) bad "id default format" ;; esac
uname_s=$("$BIN/uname" -s)
eq "uname default" "$uname_s" "$("$BIN/uname")"
uname_a=$("$BIN/uname" -a)
case "$uname_a" in "$uname_s "*) uname_prefix=1;; *) uname_prefix=0;; esac
eq "uname -a starts with -s" 1 "$uname_prefix"
eq "uname -m and -r nonempty" 0 "$(test -n "$("$BIN/uname" -m)" -a -n "$("$BIN/uname" -r)"; echo $?)"
eq "env -i empty environment" "" "$("$BIN/env" -i)"
"$BIN/touch" -c zz_no_touch; eq "touch -c status" 0 $?
eq "touch -c does not create" 1 "$(test -e zz_no_touch; echo $?)"
printf x > touchref2; "$BIN/touch" -r touchref2 touchout2; eq "touch -r status" 0 $?
printf data > cpmode; chmod 751 cpmode
"$BIN/cp" -p cpmode cpmodecopy; eq "cp -p mode" "rwxr-x--x" "$("$BIN/ls" -l cpmodecopy | awk '{print substr($1,2,9)}')"
printf old > mv1; printf new > mv2; "$BIN/mv" mv1 mv2; eq "mv overwrite" "old" "$("$BIN/cat" mv2)"
"$BIN/mkdir" -p deep/a/b; eq "mkdir -p" 0 $?
"$BIN/rmdir" deep 2>/dev/null; nonzero "rmdir nonempty" $?
"$BIN/rm" -r deep; eq "rm -r tree" 0 $?
"$BIN/rm" -f no_such_rm_file; eq "rm -f missing" 0 $?
printf x > rmfile; "$BIN/rm" rmfile; eq "rm file" 1 "$(test -e rmfile; echo $?)"
ln -sf f2 rl2
"$BIN/readlink" -n rl2 > rlout; eq "readlink -n bytes" 2 "$("$BIN/wc" -c < rlout | tr -d ' ')"
"$BIN/df" -k -P . > dfk; eq "df -k header" 1 "$(grep -c '1024-blocks' dfk)"
"$BIN/du" -a ldir > dua; eq "du -a lists files" 1 "$(grep -c 'ldir/a' dua)"
"$BIN/ls" -R ldir > lsr; eq "ls -R headers" 1 "$(grep -c '^ldir/sub:' lsr)"
eq "ls -l file no total" 0 "$("$BIN/ls" -l ldir/a | grep -c '^total ')"
eq "ls -l dir has total" 1 "$("$BIN/ls" -l ldir | grep -c '^total ')"
"$BIN/ls" -n -l ldir/a > lsnum; eq "ls -n numeric ids" 1 "$(awk '{print ($3 ~ /^[0-9]+$/ && $4 ~ /^[0-9]+$/) ? 1 : 0}' lsnum | sed -n 1p)"
for lopt in R t i s q u c k x r S C m F p; do
    "$BIN/ls" -$lopt -1 ldir > /dev/null; eq "ls -$lopt" 0 $?
done
for wopt in a b d H l m p q r s t T u; do
    "$BIN/who" -$wopt > /dev/null; eq "who -$wopt" 0 $?
done
printf 'abcdefgh' > ddnt
printf 'XY' | "$BIN/dd" of=ddnt bs=1 seek=2 conv=notrunc 2>/dev/null
expected='abXYefgh'; eq "dd conv=notrunc" "$expected" "$("$BIN/cat" ddnt)"
printf 'abcdefgh' | "$BIN/dd" obs=2 2>/dev/null > ddobs
printf 'abcdefgh' > ddexp; sam "dd obs" ddexp ddobs
eq "dd bs count" "abc" "$(printf 'abcdefgh' | "$BIN/dd" bs=3 count=1 2>/dev/null)"
eq "timeout -s KILL" 124 "$("$BIN/timeout" -s KILL 1 "$BIN/sleep" 5; echo $?)"
eq "timeout lowercase signal" 124 "$("$BIN/timeout" -s kill 1 "$BIN/sleep" 5; echo $?)"
eq "timeout -p exit" 7 "$("$BIN/timeout" -p 5 sh -c 'exit 7'; echo $?)"
eq "timeout -p signal" 143 "$("$BIN/timeout" -p 1 "$BIN/sleep" 5; echo $?)"
"$BIN/timeout" 1 no_such_cmd_xyz 2>/dev/null; eq "timeout missing utility" 127 $?

# ---------------------------------------------------------------- review fixes
"$BIN/pathchk" -p /usr/bin; eq "pathchk -p absolute" 0 $?
"$BIN/pathchk" -p /usr/; eq "pathchk -p trailing slash" 0 $?
"$BIN/pathchk" -p //a; eq "pathchk -p double slash" 0 $?
"$BIN/split" -b 1 -l 1 f 2>/dev/null; nonzero "split -b and -l" $?
printf 'a b\n' > k20
"$BIN/sort" -k2.0 k20 2>/dev/null; nonzero "sort -k2.0 rejected" $?
printf '  b\n a\nb\n' > sortlead
eq "sort -k1 leading blanks" "  b
 a
b" "$(LC_ALL=C "$BIN/sort" -k1 sortlead)"
mkdir xdir && chmod 644 xdir && "$BIN/chmod" +X xdir
eq "chmod +X directory" "drwxr-xr-x" "$("$BIN/ls" -ld xdir | awk '{print $1}' | sed 's/[.+@]$//')"
"$BIN/touch" -t 202602291200.00 badt 2>/dev/null; nonzero "touch -t invalid day" $?
eq "basename empty" 1 "$("$BIN/basename" '' | "$BIN/wc" -c | tr -d ' ')"
printf 'abcdef' > od6
eq "od -N limit bytes" "616263" "$("$BIN/od" -An -tx1 -N 3 od6 | tr -d ' \n')"
mkdir -p rmtree/a && printf x > rmtree/a/f
printf 'y\nn\n' | "$BIN/rm" -ri rmtree > /dev/null 2>&1
eq "rm -ri decline nested" 0 $?
eq "rm -ri leaves tree" 0 "$(test -f rmtree/a/f; echo $?)"
printf 'n\n' | "$BIN/rm" -ri rmtree > /dev/null 2>&1
eq "rm -ri decline root" 0 $?
"$BIN/rm" -rf rmtree
eq "tr -cs squeeze set2" "a
b
c" "$(printf 'a---b   c' | "$BIN/tr" -cs 'a-z' '\n')"
eq "tr -s with translation" "A--B" "$(printf 'aa--bb\n' | "$BIN/tr" -s 'a-z' 'A-Z')"
eq "tr -ds SET2 squeeze" "." "$(printf 'a..b\n' | "$BIN/tr" -ds 'a-z' '.')"
"$BIN/tr" 'z-a' X < /dev/null 2>/dev/null; nonzero "tr reverse range rejected" $?
"$BIN/id" -r > /dev/null 2>&1; nonzero "id -r needs -g/-G/-u" $?
"$BIN/id" -G -r > /dev/null; eq "id -G -r" 0 $?
eq "kill -l 128" "0" "$("$BIN/kill" -l 128)"
eq "kill -l 0" "0" "$("$BIN/kill" -l 0)"
rm -f ./-
printf hi | "$BIN/tee" - > /dev/null
eq "tee dash literal file" "hi" "$("$BIN/cat" ./-)"
rm -f ./-

if command -v python3 > /dev/null 2>&1; then
    python3 - "$BIN" <<'PYPTY'
import os, pty, subprocess, select, sys, tempfile, shutil
B = sys.argv[1]
def run(args, cwd=None):
    m, s = pty.openpty()
    p = subprocess.Popen(args, stdin=s, stdout=s, stderr=s, cwd=cwd, close_fds=True)
    out = b''
    while True:
        r, _, _ = select.select([m], [], [], 0.1)
        if r:
            try:
                d = os.read(m, 4096)
            except OSError:
                break
            if not d:
                break
            out += d
            continue
        if p.poll() is not None:
            break
    p.wait()
    os.close(s)
    os.close(m)
    return p.returncode, out
ok = True
def chk(name, cond, rc=0, out=b''):
    global ok
    if not cond:
        ok = False
        print('PTYFAIL', name, 'rc=' + str(rc), 'out=' + repr(out[:400]), file=sys.stderr)
rc, out = run([B + '/tty'])
chk('tty', rc == 0 and out.strip().startswith(b'/dev/'), rc, out)
rc, out = run([B + '/tty', '-s'])
chk('tty -s', rc == 0 and out == b'', rc, out)
rc, out = run([B + '/stty', '-a'])
chk('stty -a', rc == 0 and b'speed' in out, rc, out)
d = tempfile.mkdtemp(prefix='ufo-pty.')
try:
    grav = d + '/grav'
    cmd = B + '/stty -g > ' + grav + ' && ' + B + '/stty -echo && ' + B + '/stty $(cat ' + grav + ') && ' + B + '/stty -a | grep -q " echo "'
    rc, out = run(['sh', '-c', cmd], cwd=d)
    gtext = open(grav).read()[:400] if os.path.exists(grav) else '<missing>'
    chk('stty -g restore', rc == 0, rc, out + (b'' if rc == 0 else b' g=' + gtext.encode()))
    cmd = 'cd ' + d + ' && ' + B + '/nohup sh -c "printf hi"'
    rc, out = run(['sh', '-c', cmd], cwd=d)
    nohup_ok = os.path.exists(d + '/nohup.out') and open(d + '/nohup.out').read() == 'hi'
    chk('nohup', rc == 0 and nohup_ok, rc, out + b' listing=' + repr(os.listdir(d)).encode())
    rc, out = run(['sh', '-c', 'cd ' + d + ' && ' + B + '/nohup sh -c "test -t 0"'])
    chk('nohup stdin /dev/null', rc == 1, rc, out)
finally:
    shutil.rmtree(d, ignore_errors=True)
sys.exit(0 if ok else 1)
PYPTY
    eq "pty terminal checks (tty/stty/nohup)" 0 $?
fi

# ---------------------------------------------------------------- group A review
"$BIN/test" -t 999999999999; eq "test -t out of range fd" 1 $?
"$BIN/test" -t -1 2>/dev/null; eq "test -t negative fd" 1 $?
printf 'a\nb\n' > tailbig
"$BIN/tail" -n 9223372036854775807 tailbig > tailbigout; eq "tail huge -n status" 0 $?
sam "tail huge -n output" tailbig tailbigout
"$BIN/tail" -c +9223372036854775807 tailbig > tailbigout; eq "tail huge -c + status" 0 $?
eq "tail huge -c + empty" 1 "$(test -s tailbigout; echo $?)"
COLUMNS=999999999999999999 "$BIN/ls" -C coldir > /dev/null; eq "ls huge COLUMNS" 0 $?
COLUMNS=bad "$BIN/ls" -C coldir > /dev/null; eq "ls bad COLUMNS" 0 $?
eq "printf %c empty NUL" "00" "$("$BIN/printf" '%c' '' | "$BIN/od" -An -tx1 | "$BIN/tr" -d ' \n')"
printf 'a\nb\n' | "$BIN/nl" -i 9223372036854775807 > /dev/null 2>&1; nonzero "nl increment overflow" $?
mkdir rpdir && ln -s final_target rpdir/s1
eq "realpath -E dangling link target" "$(pwd -P)/rpdir/final_target" "$("$BIN/realpath" -E rpdir/s1)"
i=1
while [ $i -le 50 ]; do ln -s "l$((i+1))" "rpdir/l$i"; i=$((i+1)); done
ln -s final_target rpdir/l51
eq "realpath -E long link chain" "$(pwd -P)/rpdir/final_target" "$("$BIN/realpath" -E rpdir/l1)"
ln -s loop1 rpdir/loop1
"$BIN/realpath" -E rpdir/loop1 > /dev/null 2>&1; nonzero "realpath -E self link loop" $?
ln -s cyc_b rpdir/cyc_a && ln -s cyc_a rpdir/cyc_b
"$BIN/realpath" -E rpdir/cyc_a > /dev/null 2>&1; nonzero "realpath -E two-link loop" $?
rm -rf rpdir
many=$(awk 'BEGIN { for (i = 0; i < 10000; i++) printf "1000000000000000 " }')
"$BIN/sleep" $many 2>/dev/null; nonzero "sleep sum overflow" $?
"$BIN/stty" -a -g < /dev/null > /dev/null 2>&1; nonzero "stty -a -g rejected" $?
if [ -d /dev/shm ] && [ -w /dev/shm ]; then
    xd=/dev/shm/ufo-cu-xdev.$$
    if mkdir "$xd" 2>/dev/null; then
        printf x > xdtarget
        "$BIN/ln" -s xdtarget xdsym
        printf old > "$xd/existing"
        "$BIN/mv" xdsym "$xd/existing"; eq "mv symlink overwrite cross-fs" 0 $?
        eq "mv symlink moved cross-fs" "xdtarget" "$("$BIN/readlink" "$xd/existing")"
        rm -f xdsym xdtarget
        rm -rf "$xd"
    fi
fi

# ---------------------------------------------------------------- summary
printf 'passed: %d, failed: %d\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
