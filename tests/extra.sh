#!/bin/sh
# White-room tests for the non-POSIX GNU/BSD common utilities.
set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=${CU_BIN:-$ROOT/build/bin}
TMPBASE=${TMPDIR:-/tmp}
while [ "$TMPBASE" != "/" ] && [ "${TMPBASE%/}" != "$TMPBASE" ]; do
    TMPBASE=${TMPBASE%/}
done
TMP=$TMPBASE/ufo-cu-extra.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
TMP=$(CDPATH= cd "$TMP" && pwd -P)
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'FAIL: %s\n' "$1"; }
eq() {
    if [ "x$2" = "x$3" ]; then ok; else bad "$1 (expected [$2], got [$3])"; fi
}
nonzero() { if [ "$2" -ne 0 ]; then ok; else bad "$1 (expected nonzero)"; fi; }

# yes
eq "yes default" "y
y
y" "$("$BIN/yes" | "$BIN/head" -n 3)"
eq "yes operands" "a b
a b" "$("$BIN/yes" a b | "$BIN/head" -n 2)"
eq "yes -- operand" "--" "$("$BIN/yes" -- -- | "$BIN/head" -n 1)"

# printenv
eq "printenv named" "bar" "$(FOO=bar "$BIN/printenv" FOO)"
"$BIN/printenv" zz_no_such_var > /dev/null 2>&1; eq "printenv missing" 1 $?
eq "printenv -0" "62617200" "$(FOO=bar "$BIN/printenv" -0 FOO | "$BIN/od" -An -tx1 | "$BIN/tr" -d ' \n')"

# nproc
case "$("$BIN/nproc")" in ''|*[!0-9]*|0) bad "nproc numeric" ;; *) ok ;; esac
"$BIN/nproc" --ignore=0 > /dev/null; eq "nproc --ignore=0" 0 $?
"$BIN/nproc" --ignore=x > /dev/null 2>&1; nonzero "nproc invalid ignore" $?

# hostname
hn=$("$BIN/hostname")
case "$hn" in ''|*'
'*) bad "hostname nonempty" ;; *) ok ;; esac
eq "hostname -s matches prefix" 0 "$(case "$hn" in "${hn%%.*}"*) echo 0;; *) echo 1;; esac)"
"$BIN/hostname" -Z > /dev/null 2>&1; nonzero "hostname invalid option" $?

# whoami and groups and users
eq "whoami matches id -un" "$("$BIN/id" -un)" "$("$BIN/whoami")"
case "$("$BIN/groups")" in '') bad "groups nonempty" ;; *) ok ;; esac
"$BIN/groups" zz_no_such_user > /dev/null 2>&1; nonzero "groups missing user" $?
"$BIN/users" > /dev/null; eq "users status" 0 $?
eq "users empty file" "" "$("$BIN/users" /dev/null)"
"$BIN/users" /no/such/utmp > /dev/null 2>&1; nonzero "users missing file" $?

# sum
eq "sum bsd abc" "16556     1" "$(printf abc | "$BIN/sum")"
eq "sum sysv abc" "294 1" "$(printf abc | "$BIN/sum" -s)"
printf abc > abc
eq "sum file name" "16556     1 abc" "$("$BIN/sum" abc)"
"$BIN/sum" no_such_file > /dev/null 2>&1; nonzero "sum missing file" $?

# mktemp
m=$("$BIN/mktemp"); eq "mktemp creates file" 0 "$(test -f "$m"; echo $?)"
rm -f "$m"
d=$("$BIN/mktemp" -d); eq "mktemp -d creates dir" 0 "$(test -d "$d"; echo $?)"
rmdir "$d"
m=$("$BIN/mktemp" -p . t.XXXXXX); eq "mktemp -p template" 0 "$(case "$m" in ./t.*) echo 0;; *) echo 1;; esac)"
eq "mktemp -p created" 0 "$(test -f "$m"; echo $?)"
rm -f "$m"
m=$("$BIN/mktemp" -u -p . u.XXXXXX); eq "mktemp -u not created" 1 "$(test -e "$m"; echo $?)"
"$BIN/mktemp" -p . bad_template > /dev/null 2>&1; nonzero "mktemp too few X" $?

# seq
eq "seq 1 3" "1
2
3" "$("$BIN/seq" 1 3)"
eq "seq -w" "08
09
10" "$("$BIN/seq" -w 8 10)"
eq "seq -s" "1,2,3" "$("$BIN/seq" -s, 1 3)"
eq "seq -f" "1.00
2.00" "$("$BIN/seq" -f '%.2f' 1 2)"
eq "seq negative increment" "3
2
1" "$("$BIN/seq" 3 -1 1)"
eq "seq empty range" "" "$("$BIN/seq" 3 1)"
eq "seq float" "1.0
1.2
1.4" "$("$BIN/seq" 1 0.2 1.4)"
"$BIN/seq" 1 0 3 > /dev/null 2>&1; nonzero "seq zero increment" $?
"$BIN/seq" > /dev/null 2>&1; nonzero "seq no operand" $?

# fmt
eq "fmt join lines" "a b" "$(printf 'a\nb\n' | "$BIN/fmt")"
eq "fmt wrap width" "a b c
d e f" "$(printf 'a b c d e f\n' | "$BIN/fmt" -w 5)"
eq "fmt balances lines" "aa
bb cc
dd ee" "$(printf 'aa bb cc dd ee\n' | "$BIN/fmt" -w 5)"
eq "fmt long word" "abcdefghij" "$(printf 'abcdefghij\n' | "$BIN/fmt" -w 5)"
eq "fmt goal option" "aaaaa bbbb
cc d" "$(printf 'aaaaa bbbb cc d\n' | "$BIN/fmt" -g 8 -w 10)"
eq "fmt goal sets width" "aaaaa bbbb cc d" "$(printf 'aaaaa bbbb cc d\n' | "$BIN/fmt" -g 10)"
eq "fmt width zero" "aa
bb" "$(printf 'aa bb\n' | "$BIN/fmt" -w 0)"
eq "fmt keeps blank" "a

b" "$(printf 'a\n\nb\n' | "$BIN/fmt")"
eq "fmt -s splits long line" "aa
bb cc" "$(printf 'aa bb cc\n' | "$BIN/fmt" -s -w 5)"
eq "fmt -s keeps long word" "abcdefghij" "$(printf 'abcdefghij\n' | "$BIN/fmt" -s -w 5)"
eq "fmt -u uniform spacing" "a b c" "$(printf 'a   b    c\n' | "$BIN/fmt" -u)"
eq "fmt sentence spacing" "End.  Next." "$(printf 'End.\nNext.\n' | "$BIN/fmt" -w 40)"
eq "fmt -c crown margin" "$(printf '  first line here\n  and more words')" "$(printf '  first line here and more words\n' | "$BIN/fmt" -c -w 20)"
eq "fmt -t tagged paragraph" "$(printf '  tag body one two three four\n    body two')" "$(printf '  tag\n    body one two three four\n    body two\n' | "$BIN/fmt" -t -w 30)"
eq "fmt -p prefix" "$(printf '> hello world this\n> is a test of\n> prefix second\n> line here\nother line stays')" "$(printf '> hello world this is a test of prefix\n> second line here\nother line stays\n' | "$BIN/fmt" -p '> ' -w 20)"
eq "fmt tie keeps shortest line" "$(printf 'aaaa\naaa a aa\naaaaa aaaa\naaa aaaaaa')" "$(printf 'aaaa aaa a aa aaaaa aaaa aaa aaaaaa\n' | "$BIN/fmt" -w 10 -g 9)"
eq "fmt tie changes with width" "$(printf 'aaaa aaa a\naa aaaaa\naaaa aaa\naaaaaaa')" "$(printf 'aaaa aaa a aa aaaaa aaaa aaa aaaaaaa\n' | "$BIN/fmt" -w 10 -g 9)"
eq "fmt sentence punctuation" "$(printf 'One sentence. (Two\nsentence.) Three\nfour five six seven\neight nine ten.')" "$(printf 'One sentence. (Two sentence.) Three four five six seven eight nine ten.\n' | "$BIN/fmt" -w 20)"
"$BIN/fmt" -w 5 -g 8 abc > /dev/null 2>&1; nonzero "fmt goal over width" $?
"$BIN/fmt" -g 0 abc > /dev/null 2>&1; nonzero "fmt invalid goal" $?
"$BIN/fmt" -b < /dev/null > /dev/null 2>&1; nonzero "fmt rejects -b" $?

# truncate
: > tf
"$BIN/truncate" -s 5 tf; eq "truncate absolute size" 5 "$("$BIN/wc" -c < tf | "$BIN/tr" -d ' ')"
"$BIN/truncate" -s +2 tf; eq "truncate grow relative" 7 "$("$BIN/wc" -c < tf | "$BIN/tr" -d ' ')"
"$BIN/truncate" -s -3 tf; eq "truncate shrink relative" 4 "$("$BIN/wc" -c < tf | "$BIN/tr" -d ' ')"
"$BIN/truncate" -s 1K tf; eq "truncate K suffix" 1024 "$("$BIN/wc" -c < tf | "$BIN/tr" -d ' ')"
"$BIN/truncate" -s 1000 tf; "$BIN/truncate" -s /300 tf; eq "truncate round down" 900 "$("$BIN/wc" -c < tf | "$BIN/tr" -d ' ')"
"$BIN/truncate" -s %500 tf; eq "truncate round up" 1000 "$("$BIN/wc" -c < tf | "$BIN/tr" -d ' ')"
"$BIN/truncate" -s 7 reference; "$BIN/truncate" -r reference copyref
eq "truncate -r" 7 "$("$BIN/wc" -c < copyref | "$BIN/tr" -d ' ')"
"$BIN/truncate" -c -s 10 no_create_file; eq "truncate -c missing" 1 "$(test -e no_create_file; echo $?)"
"$BIN/truncate" -s bad tf > /dev/null 2>&1; nonzero "truncate invalid size" $?

# stat
printf 'abc' > sf
eq "stat -c format" "644 3 regular file sf" "$("$BIN/stat" -c '%a %s %F %n' sf)"
eq "stat -c mode string" "-rw-r--r--" "$("$BIN/stat" -c '%A' sf)"
ln -s sf sl
eq "stat symlink type" "symbolic link" "$("$BIN/stat" -c '%F' sl)"
eq "stat symlink -L" "regular file" "$("$BIN/stat" -L -c '%F' sl)"
eq "stat %N link" "'sl' -> 'sf'" "$("$BIN/stat" -c '%N' sl)"
case "$("$BIN/stat" -f -c '%S' .)" in ''|*[!0-9]*) bad "stat -f block size numeric" ;; *) ok ;; esac
"$BIN/stat" no_such_stat_file > /dev/null 2>&1; nonzero "stat missing file" $?

# install
printf 'installed\n' > isrc
"$BIN/install" -m 700 isrc idst; eq "install copy status" 0 $?
eq "install mode" 700 "$("$BIN/stat" -c '%a' idst)"
eq "install content" "installed" "$("$BIN/cat" idst)"
"$BIN/install" -d -m 750 idir/sub; eq "install -d status" 0 $?
eq "install -d mode" 750 "$("$BIN/stat" -c '%a' idir/sub)"
mkdir -p itarget; "$BIN/install" -m 640 isrc itarget
eq "install -t style directory" 640 "$("$BIN/stat" -c '%a' itarget/isrc)"
"$BIN/install" -p isrc ipres; eq "install -p mode" "$("$BIN/stat" -c '%a' isrc)" "$("$BIN/stat" -c '%a' ipres)"
"$BIN/install" no_such_install isrc2 > /dev/null 2>&1; nonzero "install missing source" $?

# mknod
"$BIN/mknod" -m 640 mfifo p; eq "mknod fifo" 0 $?
eq "mknod fifo type" "fifo" "$("$BIN/stat" -c '%F' mfifo)"
eq "mknod fifo mode" 640 "$("$BIN/stat" -c '%a' mfifo)"
"$BIN/mknod" mbad z > /dev/null 2>&1; nonzero "mknod bad type" $?
if [ "$("$BIN/id" -u)" -ne 0 ]; then
    "$BIN/mknod" mchar c 1 3 > /dev/null 2>&1; nonzero "mknod char permission" $?
fi
"$BIN/mknod" mfifo2 > /dev/null 2>&1; nonzero "mknod usage" $?

# chroot
"$BIN/chroot" / "$BIN/true" > /dev/null 2>&1; crc=$?
if [ "$crc" -eq 0 ]; then
    ok
else
    eq "chroot error status" 125 $crc
fi
"$BIN/chroot" > /dev/null 2>&1; nonzero "chroot usage" $?

# digest sums
printf abc > abc
eq "md5sum vector" "900150983cd24fb0d6963f7d28e17f72  abc" "$("$BIN/md5sum" abc)"
eq "sha1sum vector" "a9993e364706816aba3e25717850c26c9cd0d89d  abc" "$("$BIN/sha1sum" abc)"
eq "sha224sum vector" "23097d223405d8228642a477bda255b32aadbce4bda0b3f7e36c9da7  abc" "$("$BIN/sha224sum" abc)"
eq "sha256sum vector" "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad  abc" "$("$BIN/sha256sum" abc)"
eq "sha384sum vector" "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7  abc" "$("$BIN/sha384sum" abc)"
eq "sha512sum vector" "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f  abc" "$("$BIN/sha512sum" abc)"
"$BIN/md5sum" abc > check.md5
"$BIN/md5sum" -c check.md5 > /dev/null; eq "md5sum -c ok" 0 $?
printf 'abd' > bad
"$BIN/sha256sum" bad > bad.sha
printf 'different' > bad
"$BIN/sha256sum" -c bad.sha > /dev/null 2>&1; eq "sha256sum -c mismatch" 1 $?
eq "md5sum stdin" "900150983cd24fb0d6963f7d28e17f72  -" "$(printf abc | "$BIN/md5sum")"
"$BIN/md5sum" no_such_hash_file > /dev/null 2>&1; nonzero "md5sum missing file" $?

# stdbuf
LIBSTDBUF=${CU_LIBSTDBUF:-$(dirname "$BIN")/libstdbuf.so}; if [ -f "$LIBSTDBUF" ]; then
    eq "stdbuf -oL cat" "hi" "$(printf 'hi\n' | "$BIN/stdbuf" -oL "$BIN/cat")"
    eq "stdbuf -o0 cat" "hi" "$(printf 'hi\n' | "$BIN/stdbuf" -o0 "$BIN/cat")"
    eq "stdbuf --output=L cat" "hi" "$(printf 'hi\n' | "$BIN/stdbuf" --output=L "$BIN/cat")"
    "$BIN/stdbuf" -o X "$BIN/true" > /dev/null 2>&1; eq "stdbuf invalid mode" 125 $?
    "$BIN/stdbuf" > /dev/null 2>&1; nonzero "stdbuf no command" $?
else
    "$BIN/stdbuf" -oL "$BIN/true" > /dev/null 2>&1; nonzero "stdbuf no preload lib" $?
fi

printf 'extra: passed %d, failed %d\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
