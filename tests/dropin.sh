#!/bin/sh
# Drop-in compatibility smoke tests for shared option handling and profiles.
set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=${CU_BIN:-$ROOT/build/bin}
TMP=${TMPDIR:-/tmp}/ufo-cu-dropin.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
eq() {
    if [ "x$2" = "x$3" ]; then pass=$((pass + 1));
    else fail=$((fail + 1)); printf 'FAIL: %s (expected [%s], got [%s])\n' "$1" "$2" "$3"; fi
}

# Universal --help and --version.
for u in cat wc ls sort fmt true false echo sync nproc stdbuf mktemp stat; do
    out=$("$BIN/$u" --version 2>/dev/null); rc=$?
    eq "$u --version status" 0 "$rc"
    case "$out" in *ufo-coreutils*) pass=$((pass + 1));; *) fail=$((fail + 1)); printf 'FAIL: %s --version output\n' "$u";; esac
    out=$("$BIN/$u" --help 2>/dev/null); rc=$?
    eq "$u --help status" 0 "$rc"
    case "$out" in Usage:*) pass=$((pass + 1));; *) fail=$((fail + 1)); printf 'FAIL: %s --help output\n' "$u";; esac
done

# Long options that map to supported short options.
eq "wc --lines" "2" "$(printf 'a\nb\n' | "$BIN/wc" --lines | tr -d ' ')"
eq "head --lines=1" "a" "$(printf 'a\nb\n' | "$BIN/head" --lines=1)"
eq "tail --lines 1" "b" "$(printf 'a\nb\n' | "$BIN/tail" --lines 1)"
eq "sort --reverse" "b
a" "$(printf 'a\nb\n' | "$BIN/sort" --reverse)"
eq "cut --delimiter --fields" "b" "$(printf 'a:b:c\n' | "$BIN/cut" --delimiter=: --fields=2)"
eq "tr --delete" "bc" "$(printf 'abc\n' | "$BIN/tr" --delete a | tr -d '\n')"
eq "uniq --count" "$(printf 'a\na\nb\n' | "$BIN/uniq" -c)" "$(printf 'a\na\nb\n' | "$BIN/uniq" --count)"
eq "fmt --width" "$(printf 'aa bb cc dd ee\n' | "$BIN/fmt" -w 5)" "$(printf 'aa bb cc dd ee\n' | "$BIN/fmt" --width=5)"
eq "fmt --goal" "$(printf 'aaaaa bbbb cc d\n' | "$BIN/fmt" -g 8 -w 10)" "$(printf 'aaaaa bbbb cc d\n' | "$BIN/fmt" --goal 8 --width 10)"
printf 'hello\n' > f
eq "ls --all" "0" "$("$BIN/ls" --all >/dev/null; echo $?)"
eq "mkdir --parents" "0" "$("$BIN/mkdir" --parents a/b >/dev/null; echo $?)"
"$BIN/cp" --force f g; eq "cp --force" "hello" "$(cat g)"
"$BIN/ln" --symbolic f s; eq "ln --symbolic" "0" "$([ -L s ] && echo 0 || echo 1)"
"$BIN/rm" --force --recursive a s; eq "rm --recursive" "0" "$([ ! -e a ] && [ ! -e s ] && echo 0 || echo 1)"
eq "touch --reference" "0" "$("$BIN/touch" --reference=f t; echo $?)"

# Unique prefix matching.
eq "wc --lin" "1" "$(printf 'a\n' | "$BIN/wc" --lin | tr -d ' ')"
# An option argument that looks like a long option is not help.
"$BIN/cut" -d --help /dev/null >/dev/null 2>&1; eq "cut option argument" 2 "$?"
# Unknown and ambiguous long options fail.
"$BIN/ls" --definitely-bad >/dev/null 2>&1; eq "unknown long option" 2 "$?"
"$BIN/hostname" --sho >/dev/null 2>&1; eq "unique hostname prefix" 0 "$?"
"$BIN/hostname" --f >/dev/null 2>&1; eq "ambiguous hostname prefix" 2 "$?"

# New GNU profile commands: arch, dir, vdir, and tac.
eq "arch matches uname -m" "$(uname -m)" "$("$BIN/arch")"
"$BIN/arch" extra >/dev/null 2>&1; eq "arch extra operand" 1 "$?"

mkdir dv
: > dv/a
: > dv/b
eq "dir default columns" "$(printf 'a  b')" "$(cd dv && LC_ALL=C "$BIN/dir")"
eq "dir -1" "$(printf 'a\nb')" "$(cd dv && LC_ALL=C "$BIN/dir" -1)"
eq "dir --all -1" "$(printf '.\n..\na\nb')" "$(cd dv && LC_ALL=C "$BIN/dir" --all -1)"
eq "vdir default long" 0 "$(cd dv && LC_ALL=C "$BIN/vdir" | grep -q '^-' ; echo $?)"
eq "vdir -1" "$(printf 'a\nb')" "$(cd dv && LC_ALL=C "$BIN/vdir" -1)"
eq "vdir -C overrides long" "$(printf 'a  b')" "$(cd dv && LC_ALL=C "$BIN/vdir" -C)"

eq "tac lines" "$(printf 'c\nb\na')" "$(printf 'a\nb\nc\n' | "$BIN/tac")"
eq "tac --before" "$(printf '\n\nba')" "$(printf 'a\nb\n' | "$BIN/tac" --before)"
eq "tac --separator" "cXXbXXaXX" "$(printf 'aXXbXXcXX' | "$BIN/tac" --separator=XX)"
eq "tac -b -s" "XXXXcXXba" "$(printf 'aXXbXXcXX' | "$BIN/tac" -b -s XX)"
eq "tac --regex" "cb34a12" "$(printf 'a12b34c' | "$BIN/tac" --regex --separator='[0-9][0-9]')"

# Encoding utilities: base64 and base32.
eq "base64 encode" "aGVsbG8=" "$(printf hello | "$BIN/base64")"
eq "base64 --wrap=0" "aGVsbG8=" "$(printf hello | "$BIN/base64" --wrap=0)"
eq "base64 --decode" "hello" "$(printf 'aGVsbG8=\n' | "$BIN/base64" --decode)"
eq "base64 --ignore-garbage" "hello" "$(printf 'aG!VsbG8=\n' | "$BIN/base64" --decode --ignore-garbage)"
printf 'aG!VsbG8=\n' | "$BIN/base64" -d >/dev/null 2>&1; eq "base64 invalid" 1 "$?"
eq "base32 encode" "MFRGG===" "$(printf abc | "$BIN/base32")"
eq "base32 --wrap=0" "MFRGG===" "$(printf abc | "$BIN/base32" --wrap=0)"
eq "base32 --decode" "abc" "$(printf 'MFRGG===\n' | "$BIN/base32" --decode)"
printf '!!!!' | "$BIN/base32" -d >/dev/null 2>&1; eq "base32 invalid" 1 "$?"

# hostid, factor, and shuf.
eq "hostid format" 0 "$("$BIN/hostid" | grep -Eq '^[0-9a-f]{8}$'; echo $?)"
"$BIN/hostid" extra >/dev/null 2>&1; eq "hostid extra" 1 "$?"
eq "factor 12" "12: 2 2 3" "$("$BIN/factor" 12)"
eq "factor --exponents" "360: 2^3 3^2 5" "$("$BIN/factor" --exponents 360)"
eq "factor stdin" "$(printf '6: 2 3\n97: 97')" "$(printf '6 97\n' | "$BIN/factor")"
printf 'bad\n' | "$BIN/factor" >/dev/null 2>&1; eq "factor bad token" 1 "$?"
eq "shuf zero source" "$(printf 'a\nb\nc')" "$(printf 'a\nb\nc\n' | "$BIN/shuf" --random-source=/dev/zero)"
eq "shuf --head-count" "$(printf 'c\nb')" "$(printf 'a\nb\nc\n' | "$BIN/shuf" --random-source=/dev/zero -n 2)"
eq "shuf --echo" "$(printf 'x\ny\nz')" "$("$BIN/shuf" --random-source=/dev/zero --echo x y z)"
eq "shuf --input-range" "$(printf '1\n2\n3')" "$("$BIN/shuf" --random-source=/dev/zero --input-range=1-3)"
eq "shuf --repeat" "$(printf 'a\na\na')" "$("$BIN/shuf" --random-source=/dev/zero --repeat -n 3 -e a b)"
"$BIN/shuf" -i 5-1 >/dev/null 2>&1; eq "shuf bad range" 1 "$?"
"$BIN/shuf" -e -i 1-2 >/dev/null 2>&1; eq "shuf conflict" 1 "$?"
"$BIN/shuf" --random-source=/dev/zero -n 1 -o shuf.out -e p q; eq "shuf --output" "p" "$(cat shuf.out)"

# b2sum, shred, and pinky.
eq "b2sum -l 8" "6b  -" "$(printf abc | "$BIN/b2sum" -l 8)"
printf abc > b2f
"$BIN/b2sum" b2f > b2.list
eq "b2sum check" "b2f: OK" "$("$BIN/b2sum" --check b2.list)"
printf abc | "$BIN/b2sum" -l 7 >/dev/null 2>&1; eq "b2sum bad length" 1 "$?"
printf secretdata > shf
"$BIN/shred" --random-source=/dev/zero -n 1 -z shf
if [ "$(wc -c < shf)" -eq 4096 ] && [ "$(tr -d '\000' < shf | wc -c)" -eq 0 ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: shred default overwrite"; fi
printf abcde > shf
"$BIN/shred" --random-source=/dev/zero -s 3 -n 1 -z shf
eq "shred -s keeps tail" "de" "$(tr -d '\000' < shf)"
printf x > shf
"$BIN/shred" --random-source=/dev/zero -n 1 -z -u shf
eq "shred -u removes" 0 "$([ ! -e shf ] && echo 0 || echo 1)"
"$BIN/shred" -n 1 no_such_shred_file >/dev/null 2>&1; eq "shred missing" 1 "$?"
eq "pinky long root" 0 "$("$BIN/pinky" -l root | grep -q '^Login name: root' ; echo $?)"
"$BIN/pinky" -l >/dev/null 2>&1; eq "pinky -l no user" 1 "$?"
eq "pinky short header" 0 "$("$BIN/pinky" | head -n 1 | grep -q '^Login' ; echo $?)"
"$BIN/pinky" --bad-option >/dev/null 2>&1; eq "pinky bad option" 1 "$?"

# basenc, chcon, and runcon.
eq "basenc base64" "aGVsbG8=" "$(printf hello | "$BIN/basenc" --base64)"
eq "basenc base64url" "aGVsbG8=" "$(printf hello | "$BIN/basenc" --base64url)"
eq "basenc base32" "NBSWY3DP" "$(printf hello | "$BIN/basenc" --base32)"
eq "basenc base32hex" "D1IMOR3F" "$(printf hello | "$BIN/basenc" --base32hex)"
eq "basenc base16" "68656C6C6F" "$(printf hello | "$BIN/basenc" --base16)"
eq "basenc base2msbf" "0110100001100101011011000110110001101111" "$(printf hello | "$BIN/basenc" --base2msbf)"
eq "basenc base2lsbf" "0001011010100110001101100011011011110110" "$(printf hello | "$BIN/basenc" --base2lsbf)"
eq "basenc base58" "Cn8eVZg" "$(printf hello | "$BIN/basenc" --base58)"
eq "basenc z85 roundtrip" "abcd" "$(printf abcd | "$BIN/basenc" --z85 | "$BIN/basenc" -d --z85)"
eq "basenc decode" "hello" "$(printf 'aGVsbG8=\n' | "$BIN/basenc" -d --base64)"
printf hello | "$BIN/basenc" >/dev/null 2>&1; eq "basenc no encoding" 1 "$?"
"$BIN/chcon" 2>/dev/null; eq "chcon missing operand" 1 "$?"
if [ -d /sys/fs/selinux ]; then
    printf x > chf
    "$BIN/chcon" -t tmp_t chf; eq "chcon -t" 0 "$?"
    "$BIN/chcon" --reference=chf chf; eq "chcon reference" 0 "$?"
fi
eq "runcon current context" 0 "$("$BIN/runcon" | grep -Eq '^[^:]+:[^:]+:[^:]+' ; echo $?)"
"$BIN/runcon" true >/dev/null 2>&1; eq "runcon missing command" 125 "$?"
"$BIN/runcon" -t unconfined_t true; eq "runcon true" 0 "$?"
"$BIN/runcon" -t tmp_t true >/dev/null 2>&1; eq "runcon bad context" 125 "$?"

# numfmt.
eq "numfmt si" "1.3k" "$("$BIN/numfmt" --to=si 1234)"
eq "numfmt iec" "1.3K" "$("$BIN/numfmt" --to=iec 1234)"
eq "numfmt iec-i" "1.3Ki" "$("$BIN/numfmt" --to=iec-i 1234)"
eq "numfmt from" "1000" "$(printf '1K\n' | "$BIN/numfmt" --from=si)"
eq "numfmt round" "1.0k" "$("$BIN/numfmt" --to=si --round=nearest 1024)"
eq "numfmt format" "1.03k" "$("$BIN/numfmt" --to=si --format=%.2f 1024)"
eq "numfmt grouping" "1,234,567" "$(LC_ALL=en_US.UTF-8 "$BIN/numfmt" --grouping 1234567)"
eq "numfmt padding" "    1.0k" "$("$BIN/numfmt" --to=si --padding=8 1000)"
eq "numfmt suffix" "1.0kB" "$("$BIN/numfmt" --to=si --suffix=B 1000)"
eq "numfmt field" "a 1.0k" "$(printf 'a 1000\n' | "$BIN/numfmt" --to=si --field=2)"
eq "numfmt delimiter" "a:1.0k:b" "$(printf 'a:1000:b\n' | "$BIN/numfmt" --to=si --delimiter=: --field=2)"
eq "numfmt header" "$(printf 'head\n1.0k')" "$(printf 'head\n1000\n' | "$BIN/numfmt" --to=si --header)"
"$BIN/numfmt" abc >/dev/null 2>&1; eq "numfmt invalid abort" 2 "$?"
eq "numfmt invalid ignore" "abc" "$(printf 'abc\n' | "$BIN/numfmt" --invalid=ignore)"

# dircolors and ptx.
printf 'RESET 0\nDIR 01;34\n.tar 01;31\n' > dcfg
eq "dircolors sh" "$(printf "LS_COLORS='rs=0:di=01;34:*.tar=01;31:';\nexport LS_COLORS")" "$("$BIN/dircolors" -b dcfg)"
eq "dircolors csh" "setenv LS_COLORS 'rs=0:di=01;34:*.tar=01;31:'" "$("$BIN/dircolors" -c dcfg)"
eq "dircolors print-database" 0 "$("$BIN/dircolors" -p | grep -q '^# Configuration file for dircolors' ; echo $?)"
"$BIN/dircolors" -b no_such_dircolors_file >/dev/null 2>&1; eq "dircolors missing" 1 "$?"
eq "ptx default" "$(printf '                                       one two three\n                             one two   three\n                                 one   two three')" "$(printf 'one two three\n' | "$BIN/ptx")"
eq "ptx -f" "$(printf '                                Beta   alpha\n                                       Beta alpha')" "$(printf 'Beta alpha\n' | "$BIN/ptx" -f)"
eq "ptx -A" "$(printf ':1:                                   one two three\n:1:                         one two   three\n:1:                             one   two three')" "$(printf 'one two three\n' | "$BIN/ptx" -A)"
"$BIN/ptx" no_such_ptx_file >/dev/null 2>&1; eq "ptx missing" 1 "$?"

# GNU extensions and shared option permutation.
printf 'a\nb\n' > optf
PROFILE=$("$BIN/cat" --version | sed -n 's/^Profile: //p')
if [ "$PROFILE" = gnu ]; then
    eq "head option after operand" "a" "$("$BIN/head" optf -n 1)"
    eq "sort option after operand" "$(printf 'b\na')" "$("$BIN/sort" optf -r)"
    eq "wc option after operand file" 0 "$("$BIN/wc" optf -l | grep -q '2 optf' ; echo $?)"
else
    # BSD profile stops option parsing at the first operand.
    eq "bsd head no permutation" 1 "$("$BIN/head" optf -n 1 >/dev/null 2>&1; echo $?)"
fi
eq "wc option after operand stdin" "2" "$(printf 'a\nb\n' | "$BIN/wc" -l)"
# GNU long options added after Phase 1 review.
printf 'a\n\nb\tc\n' > catf
eq "cat --number" "$(printf '     1\ta\n     2\t\n     3\tb\tc')" "$("$BIN/cat" --number catf)"
eq "cat --number-nonblank" "$(printf '     1\ta\n\n     2\tb\tc')" "$("$BIN/cat" --number-nonblank catf)"
eq "cat --show-all" "$(printf 'a$\n$\nb^Ic$')" "$("$BIN/cat" --show-all catf)"
eq "head --quiet" "$(printf 'a\na')" "$("$BIN/head" --quiet -n 1 catf catf)"
eq "head --verbose" "$(printf '==> catf <==\na')" "$("$BIN/head" --verbose -n 1 catf)"
eq "uname --kernel-name" "$(uname -s)" "$("$BIN/uname" --kernel-name)"
eq "uname --kernel-release" "$(uname -r)" "$("$BIN/uname" --kernel-release)"
eq "date --iso-8601=seconds" "1970-01-01T00:00:00+00:00" "$(TZ=UTC "$BIN/date" -u -d @0 --iso-8601=seconds)"
eq "date --rfc-3339=ns" "1970-01-01 00:00:00.000000000+00:00" "$(TZ=UTC "$BIN/date" -u -d @0 --rfc-3339=ns)"
eq "date --rfc-email" "Thu, 01 Jan 1970 00:00:00 +0000" "$(TZ=UTC "$BIN/date" -u -d @0 --rfc-email)"
rm -f catf
# basename, dirname, env, and hashsum GNU options.
eq "basename --multiple" "$(printf 'b\nc')" "$("$BIN/basename" --multiple /a/b /x/c)"
eq "basename --suffix" "$(printf 'b\nc')" "$("$BIN/basename" --suffix=.txt /a/b.txt /x/c.txt)"
eq "basename --zero bytes" 2 "$("$BIN/basename" --zero /a/b | wc -c | tr -d ' ')"
eq "dirname --zero bytes" 3 "$("$BIN/dirname" --zero /a/b | wc -c | tr -d ' ')"
eq "env --ignore-environment" "bar" "$("$BIN/env" --ignore-environment FOO=bar "$BIN/printenv" FOO)"
eq "env --unset" "" "$(FOO=bar "$BIN/env" --unset=FOO "$BIN/printenv" FOO)"
eq "env --chdir" "/tmp" "$("$BIN/env" --chdir=/tmp "$BIN/pwd")"
eq "env --split-string" "bar" "$("$BIN/env" --split-string "FOO=bar $BIN/printenv FOO")"
printf abc > sumf
"$BIN/md5sum" sumf > sumlist
printf '00000000000000000000000000000000  missing\n' >> sumlist
eq "md5sum --ignore-missing" 0 "$("$BIN/md5sum" --ignore-missing --check sumlist >/dev/null 2>&1; echo $?)"
eq "md5sum --zero length" "$(($("$BIN/md5sum" --zero sumf | wc -c)))" "$(($("$BIN/md5sum" sumf | wc -c)))"
rm -f sumf sumlist
# cmp, wc, readlink, realpath, rm/rmdir, expand, cut, id, sync options.
printf 'abc\ndef\n' > cf1; printf 'abx\ndef\n' > cf2
eq "cmp default diff" 1 "$("$BIN/cmp" cf1 cf2 >/dev/null 2>&1; echo $?)"
eq "cmp -n equal" 0 "$("$BIN/cmp" -n1 cf1 cf2 >/dev/null 2>&1; echo $?)"
eq "cmp --bytes" 0 "$("$BIN/cmp" --bytes=1 cf1 cf2 >/dev/null 2>&1; echo $?)"
eq "cmp --ignore-initial" 1 "$("$BIN/cmp" --ignore-initial=2 cf1 cf2 >/dev/null 2>&1; echo $?)"
printf 'a b\nab\tcd\n' > wf
o=$("$BIN/wc" -L wf); eq "wc -L" 10 "$(printf '%s\n' "$o" | tr -s ' ' | sed 's/^ //;s/ wf$//')"
o=$("$BIN/wc" --total=only wf); eq "wc --total=only" "2 4 10" "$o"
eq "wc --total=never" 0 "$("$BIN/wc" --total=never wf wf 2>/dev/null | grep -c total)"
printf 'wf\0' > wf0
o=$("$BIN/wc" --files0-from=wf0 2>&1); eq "wc --files0-from" 1 "$(printf '%s\n' "$o" | grep -c 'wf')"
ln -s cf1 rl1; ln -s rl1 rl2; ln -s no_such_link dangling
o=$("$BIN/readlink" -f rl2); eq "readlink -f" "$(pwd)/cf1" "$o"
eq "readlink -e dangling" 1 "$("$BIN/readlink" -e dangling >/dev/null 2>&1; echo $?)"
eq "readlink -m missing" "$(pwd)/not_here" "$("$BIN/readlink" -m not_here)"
eq "readlink --zero bytes" 4 "$("$BIN/readlink" --zero rl1 2>/dev/null | wc -c | tr -d ' ')"
eq "realpath -m missing" "$(pwd)/not_here" "$("$BIN/realpath" -m not_here)"
eq "realpath -s link" "$(pwd)/rl1" "$("$BIN/realpath" -s rl1)"
eq "realpath -z bytes" "$(($(printf %s "$(pwd)/cf1" | wc -c) + 1))" "$("$BIN/realpath" -z cf1 | wc -c | tr -d ' ')"
eq "realpath --relative-to" "cf1" "$("$BIN/realpath" --relative-to="$(pwd)" cf1)"
printf 'a:b:c\n' > cutf
eq "cut --complement" "a:c" "$("$BIN/cut" -d: --complement -f2 cutf)"
eq "cut --output-delimiter" "a,c" "$("$BIN/cut" -d: -f1,3 --output-delimiter=, cutf)"
printf '\ta\n' > expf
eq "expand -i" "$(printf '        a')" "$("$BIN/expand" -i expf)"
mkdir rmv1; o=$("$BIN/rmdir" -v rmv1); eq "rmdir -v" "rmdir: removing directory, 'rmv1'" "$o"
printf x > rmvf; o=$("$BIN/rm" -v rmvf); eq "rm -v" "removed 'rmvf'" "$o"
mkdir rmvd; o=$("$BIN/rm" -d -v rmvd); eq "rm -d -v" "removed directory 'rmvd'" "$o"
printf 'abc' > trf; eq "tr -t" "xyc" "$(printf 'abc' | "$BIN/tr" -t abc xy)"
echo abc > synf; eq "sync -d" 0 "$("$BIN/sync" -d synf; echo $?)"
if [ -r /proc/self/attr/current ]; then
  eq "id -Z" "$(cat /proc/self/attr/current)" "$("$BIN/id" -Z)"
fi
rm -f cf1 cf2 wf wf0 rl1 rl2 dangling cutf expf rmvf trf synf
# chmod/chown/chgrp, ln/mv/install, tee/timeout/env debug options.
touch cmf cmref; chmod 600 cmref; chmod 644 cmf
"$BIN/chmod" --reference=cmref cmf; eq "chmod --reference" 600 "$(stat -c %a cmf)"
o=$("$BIN/chmod" -v 755 cmf); eq "chmod -v" "mode of 'cmf' changed from 0600 (rw-------) to 0755 (rwxr-xr-x)" "$o"
o=$("$BIN/chmod" -v 755 cmf); eq "chmod -v retained" "mode of 'cmf' retained as 0755 (rwxr-xr-x)" "$o"
o=$("$BIN/chown" -v "$(id -u):$(id -g)" cmf); eq "chown -v" "ownership of 'cmf' retained as $(id -un):$(id -gn)" "$o"
o=$("$BIN/chgrp" -v "$(id -g)" cmf); eq "chgrp -v" "group of 'cmf' retained as $(id -gn)" "$o"
"$BIN/chown" --reference=cmref cmf; "$BIN/chgrp" --reference=cmref cmf; eq "chown/chgrp --reference" 0 "$?"
printf a > lnsrc; printf b > lndst
"$BIN/ln" -sfv lnsrc lndst > lno; eq "ln -sfv" "'lndst' -> 'lnsrc'" "$(cat lno)"
mkdir lntd; "$BIN/ln" -s lnsrc lntd/lnk; eq "ln target dir" lnsrc "$("$BIN/readlink" lntd/lnk)"
printf new > mva; printf old > mvb; "$BIN/mv" -n mvb mva; eq "mv -n keeps dest" new "$(cat mva)"
printf newer > mvs; printf older > mvd; touch -d @100 mvd; "$BIN/mv" -u mvs mvd; eq "mv -u moves" newer "$(cat mvd)"
mkdir mvtd; printf x > mvs2; o=$("$BIN/mv" -v -t mvtd mvs2); eq "mv -v -t" "renamed 'mvs2' -> 'mvtd/mvs2'" "$o"
printf one > ifile; mkdir itd; "$BIN/install" -m 644 ifile itd/ifile; "$BIN/install" -b -m 644 ifile itd/ifile; eq "install -b backup" 0 "$(test -f itd/ifile~; echo $?)"
printf 'hello' > teef; printf 'hello' | "$BIN/tee" --output-error=warn teef > /dev/null; eq "tee --output-error" "hello" "$(cat teef)"
printf 'abc' | "$BIN/tee" -p teef > /dev/null; eq "tee -p" 0 "$?"
printf '' | "$BIN/timeout" -v 0.01 true 2>tout; eq "timeout --verbose" 0 "$(wc -c < tout | tr -d ' ')"
printf '' | "$BIN/timeout" -v 0.01 sleep 1 2>tout; eq "timeout -v message" 1 "$(grep -c 'sending signal TERM' tout)"
"$BIN/env" --debug FOO=bar "$BIN/true" > /dev/null 2>tout; eq "env --debug" 1 "$(grep -c 'executing:' tout)"
rm -f cmf cmref lnsrc lndst lno mva mvb mvs mvd mvs2 ifile teef tout; rm -rf lntd mvtd itd
# join/date/csplit/split/mkdir additions.
printf 'A x\nb y\n' > jn1; printf 'a X\nb Z\n' > jn2
o=$("$BIN/join" -i jn1 jn2); eq "join -i" "A x X
b y Z" "$o"
printf 'a\0b\0' > jn3; eq "join -z" 1 "$("$BIN/join" -z jn3 jn3 | tr '\0' '\n' | grep -c '^a$')"
printf '2020-01-02\n2020-03-04\n' > dtf
if [ -x /usr/bin/date ]; then
    eq "date -f" "$(/usr/bin/date -u -f dtf '+%Y-%m-%d')" "$("$BIN/date" -u -f dtf '+%Y-%m-%d')"
    eq "date -r" "$(/usr/bin/date -u -r dtf '+%Y-%m-%d')" "$("$BIN/date" -u -r dtf '+%Y-%m-%d')"
fi
printf 'a\nb\nc\n' > csf; mkdir csd; (cd csd && "$BIN/csplit" -s -b '%03d' ../csf 2 >/dev/null && eq "csplit -b" 0 "$([ -f xx000 ]; echo $?)")
(cd csd && rm -f * && "$BIN/csplit" -s -z ../csf 1 >/dev/null && eq "csplit -z" 0 "$([ -f xx00 ]; echo $?)")
mkdir spd; "$BIN/split" -e -l 1 /dev/null spd/x >/dev/null 2>&1; eq "split -e empty" 0 "$(ls spd | wc -l | tr -d ' ')"
printf 'a\nb\nc\n' > spi; "$BIN/split" -u -l 2 spi spd/y; eq "split -u" "a
b" "$(cat spd/yaa)"
mkdir mkd; o=$("$BIN/mkdir" -v mkd/sub); eq "mkdir -v" "mkdir: created directory 'mkd/sub'" "$o"
rm -f jn1 jn2 jn3 dtf csf spi; rm -rf csd spd mkd
# cp, sort, tail, split, date additions.
printf src > cpa1; "$BIN/cp" -v cpa1 cpb1 > cpo; eq "cp -v" "'cpa1' -> 'cpb1'" "$(cat cpo)"
"$BIN/cp" -sv cpa1 cpc1 >/dev/null; eq "cp -s" cpa1 "$("$BIN/readlink" cpc1)"
ln cpa1 cph1; "$BIN/cp" -l cph1 cpl1; eq "cp -l" 0 "$(test cph1 -ef cpl1; echo $?)"
"$BIN/cp" -b cpa1 cpb1; eq "cp -b" 0 "$(test -f cpb1~; echo $?)"
printf old > cpn1; "$BIN/cp" -n cpa1 cpn1; eq "cp -n" old "$(cat cpn1)"
printf newer > cpu1; printf old > cpu2; touch -d @100 cpu2; "$BIN/cp" -u cpu1 cpu2; eq "cp -u" newer "$(cat cpu2)"
mkdir cptd1; "$BIN/cp" -t cptd1 cpa1; eq "cp -t" 0 "$(test -f cptd1/cpa1; echo $?)"
"$BIN/cp" -T cpa1 cptd1 >/dev/null 2>&1; eq "cp -T" 1 "$?"
printf 'a 1\na 2\n' > ssort; eq "sort -s" "a 1
a 2" "$("$BIN/sort" -s -k1,1 ssort)"
printf '1K\n2M\n500\n' > shum; eq "sort -h" "$(printf '500\n1K\n2M')" "$("$BIN/sort" -h shum)"
printf '1e3\n20\n-5\n' > sgen; eq "sort -g" "$(printf -- '-5\n20\n1e3')" "$("$BIN/sort" -g sgen)"
printf 'Mar x\nJan y\n' > smon; eq "sort -M" "Jan y
Mar x" "$("$BIN/sort" -M smon)"
printf 'b\0a\0' > sz; eq "sort -z" "a" "$("$BIN/sort" -z sz | tr '\0' '\n' | head -1)"
printf 'ssort\0' > slist; eq "sort --files0-from" 1 "$("$BIN/sort" --files0-from=slist | grep -c '^a 1$')"
printf 'a\nb\nc\n' > tfile; eq "tail --verbose" "==> tfile <==" "$("$BIN/tail" --verbose -n1 tfile | head -1)"
printf 'a\0b\0c\0' > tz; eq "tail -z" c "$("$BIN/tail" -z -n1 tz | tr -d '\0')"
eq "tail --pid" 0 "$("$BIN/tail" -f --pid=999999 -n1 tfile >/dev/null; echo $?)"
printf 'aaa bbb\nccc\n' > sbin; mkdir sb1; (cd sb1 && "$BIN/split" -C 4 ../sbin x); eq "split -C" 3 "$(ls sb1 | wc -l | tr -d ' ')"
mkdir sb2; (cd sb2 && "$BIN/split" -t . -l 1 ../sbin x); eq "split -t" 1 "$(ls sb2 | wc -l | tr -d ' ')"
if [ -x /usr/bin/date ]; then
    eq "date --resolution" "$(/usr/bin/date --resolution)" "$("$BIN/date" --resolution)"
    eq "date -s status" 1 "$("$BIN/date" -u -s '2020-01-01' >/dev/null 2>&1; echo $?)"
fi
"$BIN/stat" --cached=always tfile >/dev/null 2>&1; eq "stat --cached" 0 "$?"
rm -f cpa1 cpb1 cpc1 cph1 cpl1 cpb1~ cpn1 cpu1 cpu2 ssort shum sgen smon sz slist tfile tz sbin; rm -rf cptd1 sb1 sb2
# cksum and ls additions.
printf abc > ckf; eq "cksum -a md5" "MD5 (ckf) = 900150983cd24fb0d6963f7d28e17f72" "$("$BIN/cksum" -a md5 ckf)"
eq "cksum -a sha256" "$(/usr/bin/cksum -a sha256 ckf 2>/dev/null)" "$("$BIN/cksum" -a sha256 ckf)"
eq "cksum -a crc32b" "891568578 3 ckf" "$("$BIN/cksum" -a crc32b ckf)"
"$BIN/cksum" -a md5 ckf > cksumlist; eq "cksum --check" "ckf: OK" "$("$BIN/cksum" -a md5 -c cksumlist)"
eq "cksum --zero" 1 "$("$BIN/cksum" -a md5 -z ckf | tr '\0' '\n' | grep -c '^MD5')"
"$BIN/cksum" -l 16 ckf >/dev/null 2>&1; eq "cksum --length error" 1 "$?"
mkdir lsd; touch lsd/a.txt lsd/b.txt lsd/c.log lsd/x~
eq "ls --ignore-backups" 0 "$("$BIN/ls" -B lsd | grep -c 'x~')"
eq "ls --ignore" 0 "$("$BIN/ls" -I '*.txt' lsd | grep -c 'txt')"
eq "ls --sort=extension" "$(/usr/bin/ls --sort=extension lsd 2>/dev/null)" "$("$BIN/ls" --sort=extension lsd)"
eq "ls --width" "$(/usr/bin/ls --width=5 lsd 2>/dev/null)" "$("$BIN/ls" --width=5 lsd)"
eq "ls -Q" "$(/usr/bin/ls -Q lsd 2>/dev/null)" "$("$BIN/ls" -Q lsd)"
truncate -s 2048 lsbig; eq "ls -lh" "$(/usr/bin/ls -lh lsbig 2>/dev/null | awk '{print $5}')" "$("$BIN/ls" -lh lsbig | awk '{print $5}')"
"$BIN/ls" --indicator-style=slash lsd/a.txt >/dev/null; eq "ls --indicator-style" 0 "$?"
"$BIN/ls" --time=ctime --time-style=long-iso -l lsbig >/dev/null; eq "ls --time --time-style" 0 "$?"
"$BIN/ls" -k --literal --escape --dired --context lsd >/dev/null 2>&1; eq "ls extra options" 0 "$?"
rm -f ckf cksumlist lsbig; rm -rf lsd
# du, df, od strings, kill, pr additions.
mkdir -p dud/sub; printf 12345 > dud/f; printf 123456 > dud/sub/g
eq "du -b" "$(/usr/bin/du -b dud 2>/dev/null)" "$("$BIN/du" -b dud)"
eq "du -h" "$(/usr/bin/du -h dud 2>/dev/null)" "$("$BIN/du" -h dud)"
eq "du --max-depth" "$(/usr/bin/du -d 1 -B1 dud 2>/dev/null)" "$("$BIN/du" -d 1 -B1 dud)"
eq "du --total" "$(/usr/bin/du -c -k dud 2>/dev/null)" "$("$BIN/du" -c -k dud)"
eq "du --separate-dirs" "$(/usr/bin/du -S -k dud 2>/dev/null)" "$("$BIN/du" -S -k dud)"
printf 'dud\0' > duf0; eq "du --files0-from" "$(/usr/bin/du -k --files0-from=duf0 2>/dev/null)" "$("$BIN/du" -k --files0-from=duf0)"
df -i / >/dev/null 2>&1; eq "df -i" 0 "$("$BIN/df" -i / >/dev/null; echo $?)"
eq "df -T" 1 "$("$BIN/df" -T / | grep -c 'Filesystem Type')"
eq "df --block-size" 1 "$("$BIN/df" --block-size=1M / | grep -c '1M-blocks')"
printf 'abc\0defgh\0' > ods; eq "od --strings" "$(/usr/bin/od --strings ods 2>/dev/null)" "$("$BIN/od" --strings ods)"
eq "od --strings=5" "$(/usr/bin/od --strings=5 ods 2>/dev/null)" "$("$BIN/od" --strings=5 ods)"
"$BIN/kill" --list=15 > kout; eq "kill --list" TERM "$(cat kout)"
"$BIN/kill" -0 $$; eq "kill -0" 0 "$?"
printf 'a\nb\nc\nd\n' > prf; eq "pr --pages" "$(/usr/bin/pr -t --pages=1:1 prf 2>/dev/null)" "$("$BIN/pr" -t --pages=1:1 prf)"
eq "pr -S" "$(/usr/bin/pr -t -w 10 -S'|' -2 prf 2>/dev/null)" "$("$BIN/pr" -t -w 10 -S'|' -2 prf)"
rm -f duf0 ods kout prf; rm -rf dud
# Pre-epoch time_t -1 is a valid time, not an error.
eq "date pre-epoch" "$(TZ=UTC /usr/bin/date -d '1969-12-31 23:59:59' +%s 2>/dev/null)" "$(TZ=UTC "$BIN/date" -d '1969-12-31 23:59:59' +%s)"
TZ=UTC "$BIN/touch" -d '1969-12-31T23:59:59Z' preepoch; eq "touch pre-epoch" 0 "$?"
eq "touch pre-epoch mtime" -1 "$(stat -c %Y preepoch)"
TZ=UTC "$BIN/touch" -d '1969-12-31 23:59:59' preepoch2; eq "touch local pre-epoch" 0 "$?"
rm -f preepoch preepoch2
eq "date -d iso" "2020-01-02 03:04:05" "$(TZ=UTC "$BIN/date" -u -d '2020-01-02 03:04:05' '+%Y-%m-%d %H:%M:%S')"
eq "date -d epoch" "1970-01-01 00:00:00" "$(TZ=UTC "$BIN/date" -u -d '@0' '+%Y-%m-%d %H:%M:%S')"
"$BIN/date" -d notadate >/dev/null 2>&1; eq "date -d invalid" 1 "$?"
eq "sort -V" "$(printf '1.2\n1.10\n2\n10')" "$(printf '10\n2\n1.10\n1.2\n' | "$BIN/sort" -V)"
eq "sort --version-sort" "$(printf '1.2\n1.10\n2\n10')" "$(printf '10\n2\n1.10\n1.2\n' | "$BIN/sort" --version-sort)"
eq "uniq -i" "a" "$(printf 'a\nA\na\n' | "$BIN/uniq" -i)"
eq "uniq -D" "$(printf 'a\na\nb\nb\nb')" "$(printf 'a\na\nb\nb\nb\nc\n' | "$BIN/uniq" -D)"
eq "uniq --all-repeated=prepend" "$(printf '\na\na\n\nb\nb\nb')" "$(printf 'a\na\nb\nb\nb\nc\n' | "$BIN/uniq" --all-repeated=prepend)"
eq "uniq --all-repeated=separate" "$(printf 'a\na\n\nb\nb\nb')" "$(printf 'a\na\nb\nb\nb\nc\n' | "$BIN/uniq" --all-repeated=separate)"
"$BIN/uniq" -D -c >/dev/null 2>&1; eq "uniq -D -c" 1 "$?"
(
    cd "$TMP" || exit 1
    mkdir sp
    printf 'abcde' > sp/in
)
eq "split -n sizes" '[ab][cd][e]' "$(cd sp && "$BIN/split" -n 3 in p && printf '[%s][%s][%s]' "$(cat paa)" "$(cat pab)" "$(cat pac)")"
eq "split -n extract" 'cd' "$(printf 'abcde' | "$BIN/split" -n 2/3 -)"
rm -rf sp
mkdir -p cpa/b cpt
printf hi > cpa/b/f
"$BIN/cp" --parents cpa/b/f cpt; eq "cp --parents file" 0 "$?"
eq "cp --parents tree" hi "$(cat cpt/cpa/b/f)"
"$BIN/cp" --parents cpa/b/f missingtarget >/dev/null 2>&1; eq "cp --parents needs dir" 1 "$?"
rm -rf cpa cpt
mkdir colord; : > colord/c.tar
eq "ls --color always" "$(printf '\033[0m\033[35mc.tar\033[0m')" "$(cd colord && LS_COLORS='*.tar=35' "$BIN/ls" --color=always -1 c.tar)"
eq "ls --color never" c.tar "$(cd colord && LS_COLORS='*.tar=35' "$BIN/ls" --color=never -1 c.tar)"
eq "ls --color auto pipe" c.tar "$(cd colord && LS_COLORS='*.tar=35' "$BIN/ls" --color=auto -1 c.tar)"
rm -rf colord
# fmt tab width and tagged mode.
printf '\tone two three four five six seven\n\tsecond line here\n' > fmt_tab
eq "fmt tab width" "$(printf '\tone two\n\tthree four\n\tfive six\n\tseven second\n\tline here')" "$("$BIN/fmt" -w 20 fmt_tab)"
eq "fmt tagged" "$(printf '\tone two\nthree four five\nsix seven\n\tsecond\nline here')" "$("$BIN/fmt" -t -w 20 fmt_tab)"
rm -f fmt_tab
# od multi-type and printable suffix.
printf 'Hello world\n' > odin
eq "od z suffix" 0 "$("$BIN/od" -t x1z odin | grep -q '>Hello world\.<' ; echo $?)"
eq "od multi type" 0 "$("$BIN/od" -t x1 -t c odin > odout; [ "$(awk 'NR==1{print length($0)}' odout)" = "$(awk 'NR==2{print length($0)}' odout)" ] && [ "$(awk 'NR==1{print length($0)}' odout)" = 55 ]; echo $?)"
rm -f odin odout
printf 'Hello\tworld\n\001\177\377\200 abc\n' > odedge
for o in '-ta' '-tf4' '-tf8' '-td2 -tx1' '-t x1 -t x2' '-t x1 -t c'; do
    /usr/bin/od $o odedge > odho 2>/dev/null
    "$BIN/od" $o odedge > odoo
    if cmp -s odho odoo; then pass=$((pass + 1)); else fail=$((fail + 1)); printf 'FAIL: od %s\n' "$o"; fi
done
printf 'abcdefghij' > ddedge
eq "dd skip_bytes" "cdefghij" "$(printf 'abcdefghij' | "$BIN/dd" iflag=skip_bytes skip=2 bs=1 count=99 status=none)"
eq "dd count_bytes" "abc" "$(printf 'abcdefghij' | "$BIN/dd" iflag=count_bytes count=3 bs=4 status=none)"
eq "dd status none" "" "$(printf 'abcdefghij' | "$BIN/dd" bs=4 count=1 status=none 2>&1 >/dev/null)"
eq "dd fullblock" "abc" "$(printf 'abc' | "$BIN/dd" iflag=fullblock bs=10 count=1 status=none)"
eq "dd append" "xyab" "$(printf 'xy' > ddapp; printf 'abc' | "$BIN/dd" of=ddapp bs=2 count=1 oflag=append conv=notrunc status=none; cat ddapp)"
rm -f odedge odho odoo ddedge ddapp
# ls -l mode indicator where the filesystem supplies a security context.
: > lsf
case "$(ls -l lsf | awk '{print $1}')" in
    ?????????[.+@]) eq "ls -l mode indicator" "$(ls -l lsf | awk '{print $1}')" "$("$BIN/ls" -l lsf | awk '{print $1}')" ;;
    *) pass=$((pass + 1)) ;;
esac
rm -f lsf
# BSD-only utilities.
printf 'abc\ndef\n' > bsd_in
eq "rev" "$(printf 'cba\nfed')" "$("$BIN/rev" bsd_in)"
printf 'abcdef\nxyz\n' > bsd_in
eq "colrm range" "$(printf 'aef\nx')" "$("$BIN/colrm" 2 4 < bsd_in)"
printf 'a\tb\tc\n1\t2\t3\nlong\tx\ty\n' > bsd_in
eq "column table" "$(printf 'a     b  c\n1     2  3\nlong  x  y')" "$("$BIN/column" -t -s "$(printf '\t')" bsd_in)"
printf 'hello\n' > bsd_in
eq "hexdump canonical" "00000000  68 65 6c 6c 6f 0a                                 |hello.|" "$("$BIN/hexdump" -C bsd_in | sed -n '1p')"
eq "hexdump final offset" "00000006" "$("$BIN/hexdump" -C bsd_in | sed -n '2p')"
printf 'a\nab\nabc\nb\n' > bsd_in
eq "look prefix" "$(printf 'a\nab\nabc')" "$("$BIN/look" a bsd_in)"
eq "look no match" 1 "$("$BIN/look" z bsd_in >/dev/null; echo $?)"
printf 'hello\nworld\n' > bsd_in
eq "col plain" "$(printf 'hello\nworld')" "$("$BIN/col" < bsd_in)"
eq "colcrt plain" "$(printf 'hello\nworld')" "$("$BIN/colcrt" bsd_in)"
eq "ul plain" "$(printf 'hello\nworld')" "$("$BIN/ul" bsd_in)"
eq "wall file status" 0 "$("$BIN/wall" bsd_in >/dev/null 2>&1; echo $?)"
rm -f bsd_in
# Block-size environment variables and POSIXLY_CORRECT.
dd if=/dev/zero of=bsfile bs=4096 count=1 2>/dev/null
K=$("$BIN/ls" -sk bsfile | awk '{print $1}')
eq "ls -s default block size" "$( [ "$PROFILE" = bsd ] && echo $((K * 2)) || echo "$K" )" "$("$BIN/ls" -s bsfile | awk '{print $1}')"
eq "ls -s BLOCK_SIZE=512" "$((K * 2))" "$(BLOCK_SIZE=512 "$BIN/ls" -s bsfile | awk '{print $1}')"
eq "ls -s BLOCK_SIZE=1K" "$K" "$(BLOCK_SIZE=1K "$BIN/ls" -s bsfile | awk '{print $1}')"
eq "ls -s POSIXLY_CORRECT" "$((K * 2))" "$(POSIXLY_CORRECT=1 "$BIN/ls" -s bsfile | awk '{print $1}')"
D=$("$BIN/du" -k bsfile | awk '{print $1}')
eq "du default block size" "$( [ "$PROFILE" = bsd ] && echo $((D * 2)) || echo "$D" )" "$("$BIN/du" bsfile | awk '{print $1}')"
eq "du BLOCK_SIZE=512" "$((D * 2))" "$(BLOCK_SIZE=512 "$BIN/du" bsfile | awk '{print $1}')"
eq "du BLOCK_SIZE=1K" "$D" "$(BLOCK_SIZE=1K "$BIN/du" bsfile | awk '{print $1}')"
eq "du POSIXLY_CORRECT" "$((D * 2))" "$(POSIXLY_CORRECT=1 "$BIN/du" bsfile | awk '{print $1}')"
rm -f bsfile
# QUOTING_STYLE for ls.
mkdir qdir
: > 'qdir/a b'
: > 'qdir/e"f'
: > "qdir/g'h"
: > qdir/plain
eq "ls QUOTING_STYLE literal" "$(printf 'a b\ne"f\ng'\''h\nplain')" "$(cd qdir && LC_ALL=C QUOTING_STYLE=literal "$BIN/ls" -1)"
eq "ls QUOTING_STYLE shell" "$(printf "'a b'\n'e\"f'\n\"g'h\"\nplain")" "$(cd qdir && LC_ALL=C QUOTING_STYLE=shell "$BIN/ls" -1)"
eq "ls QUOTING_STYLE shell-always" "$(printf "'a b'\n'e\"f'\n\"g'h\"\n'plain'")" "$(cd qdir && LC_ALL=C QUOTING_STYLE=shell-always "$BIN/ls" -1)"
eq "ls QUOTING_STYLE shell-escape" "$(printf "'a b'\n'e\"f'\n\"g'h\"\nplain")" "$(cd qdir && LC_ALL=C QUOTING_STYLE=shell-escape "$BIN/ls" -1)"
eq "ls QUOTING_STYLE c" "$(printf '"a b"\n"e\\"f"\n"g'\''h"\n"plain"')" "$(cd qdir && LC_ALL=C QUOTING_STYLE=c "$BIN/ls" -1)"
eq "ls QUOTING_STYLE escape" "$(printf 'a\\ b\ne"f\ng'\''h\nplain')" "$(cd qdir && LC_ALL=C QUOTING_STYLE=escape "$BIN/ls" -1)"
rm -rf qdir

# Profile is recorded by configure/build and shown by --version.
case "$("$BIN/cat" --version)" in *"Profile: gnu"*|*"Profile: bsd"*) pass=$((pass + 1));; *) fail=$((fail + 1)); echo "FAIL: profile line";; esac

printf 'dropin: passed %d, failed %d\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
