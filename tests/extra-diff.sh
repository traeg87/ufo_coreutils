#!/bin/sh
# Black-room comparison of extra utilities with GNU reference tools.
# The reference prefix can be set with EXTRA_GNU_REF (for example /usr/bin/).
# Skips a tool when the reference is not available.
set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
BIN=${CU_BIN:-$ROOT/build/bin}
REF=${EXTRA_GNU_REF:-}
TMPBASE=${TMPDIR:-/tmp}
while [ "$TMPBASE" != "/" ] && [ "${TMPBASE%/}" != "$TMPBASE" ]; do
    TMPBASE=${TMPBASE%/}
done
TMP=$TMPBASE/ufo-cu-extra-diff.$$
mkdir -p "$TMP" || { echo "cannot create $TMP"; exit 1; }
TMP=$(CDPATH= cd "$TMP" && pwd -P)
trap 'cd / 2>/dev/null; rm -rf "$TMP"' EXIT HUP INT TERM
cd "$TMP" || exit 1

pass=0
fail=0
skip=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'DIFF: %s\n' "$1"; }
skipped() { skip=$((skip + 1)); }

ref_cmd() {
    if [ -n "$REF" ]; then
        if [ -x "$REF$1" ]; then printf '%s' "$REF$1"; return 0; fi
        return 1
    fi
    c=$(command -v "$1" 2>/dev/null) || return 1
    # Use only GNU coreutils references; BSD/macOS tools behave differently.
    "$c" --version 2>/dev/null | grep -q 'GNU coreutils' || return 1
    printf '%s' "$c"
}

run_cmp() {
    desc=$1; tool=$2; shift 2
    ref=$(ref_cmd "$tool") || { skipped; return; }
    LC_ALL=C "$BIN/$tool" "$@" > ours.out 2>/dev/null; os=$?
    LC_ALL=C "$ref" "$@" > ref.out 2>/dev/null; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok
    else bad "$desc (status ours=$os ref=$rs; ours=[$(cat ours.out | tr '\n' '|')] ref=[$(cat ref.out | tr '\n' '|')])"
    fi
}

stdin_cmp() {
    desc=$1; tool=$2; input=$3; shift 3
    ref=$(ref_cmd "$tool") || { skipped; return; }
    printf '%b' "$input" | LC_ALL=C "$BIN/$tool" "$@" > ours.out 2>/dev/null; os=$?
    printf '%b' "$input" | LC_ALL=C "$ref" "$@" > ref.out 2>/dev/null; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok
    else bad "$desc (status ours=$os ref=$rs; ours=[$(cat ours.out | tr '\n' '|')] ref=[$(cat ref.out | tr '\n' '|')])"
    fi
}

printf abc > abc
for t in md5sum sha1sum sha224sum sha256sum sha384sum sha512sum; do
    run_cmp "$t file" "$t" abc
    stdin_cmp "$t stdin" "$t" abc
done
printf 'abd' > abd
run_cmp "sum file" sum abc
run_cmp "sum -s file" sum -s abc
stdin_cmp "sum stdin" sum abc
for args in "1 3" "-w 8 10" "-s, 1 3" "-f %.2f 1 3" "3 -1 1" "3 1" "1 0.2 1.4"; do
    # shellcheck disable=SC2086
    run_cmp "seq $args" seq $args
done
run_cmp "seq invalid zero incr" seq 1 0 3
stdin_cmp "fmt join" fmt 'a
b
c
'
stdin_cmp "fmt width" fmt 'a b c d e f
' -w 5
stdin_cmp "fmt width2" fmt 'aa bb cc dd
' -w 5
stdin_cmp "fmt balance" fmt 'aa bb cc dd ee
' -w 5
stdin_cmp "fmt goal" fmt 'aaaaa bbbb cc d
' -g 8 -w 10
stdin_cmp "fmt width zero" fmt 'aa bb cc
' -w 0
stdin_cmp "fmt long word" fmt 'abcdefghij
' -w 5
stdin_cmp "fmt -s split" fmt 'aa bb cc
' -s -w 5
stdin_cmp "fmt -s long" fmt 'abcdefghij
' -s -w 5
stdin_cmp "fmt blank" fmt 'a

b
'
stdin_cmp "fmt sentence" fmt 'End.
Next.
' -w 40
stdin_cmp "fmt uniform" fmt 'a   b    c
' -u -w 40
stdin_cmp "fmt crown" fmt '  first line here and more words
    second line here and more words
    third line here and more words
' -c -w 20
stdin_cmp "fmt tagged" fmt '  tag
    body one two three four
    body two
  tag2
    body three
' -t -w 30
stdin_cmp "fmt prefix" fmt '> hello world this is a test of prefix
> second line here
other line stays
' -p '> ' -w 20
stdin_cmp "fmt indent" fmt '  first line and more words here
    second line and more
    third line and more
' -w 20
stdin_cmp "fmt punctuation" fmt 'xx x xxxx x xxxx xxxx! xxxxx x
' -w 12
stdin_cmp "fmt tie" fmt 'aaaa aaa a aa aaaaa aaaa aaa aaaaaa
' -w 10 -g 9
stdin_cmp "fmt tie width" fmt 'aaaa aaa a aa aaaaa aaaa aaa aaaaaaa
' -w 10 -g 9
stdin_cmp "fmt sentence parens" fmt 'One sentence. (Two sentence.) Three four five six seven eight nine ten.
' -w 20
stdin_cmp "base64 encode" base64 'hello world\n'
stdin_cmp "base64 wrap" base64 'abcdefghijklmnopqrstuvwxyz0123456789' -w 10
stdin_cmp "base64 decode" base64 'aGVsbG8=\n' -d
stdin_cmp "base64 ignore" base64 'aG!VsbG8=\n' -d -i
stdin_cmp "base64 bad" base64 '!!!!' -d
stdin_cmp "base32 encode" base32 'hello world\n'
stdin_cmp "base32 wrap" base32 'abcdefghijklmnopqrstuvwxyz0123456789' -w 10
stdin_cmp "base32 decode" base32 'NBSWY3DPEB3W64TMMQFA====\n' -d
stdin_cmp "base32 bad" base32 '!!!!' -d
stdin_cmp "factor stdin" factor '12 15 97\n'
run_cmp "factor args" factor 12 360 7919
run_cmp "factor -h" factor -h 360 12
run_cmp "factor max" factor 18446744073709551615
run_cmp "hostid" hostid
stdin_cmp "b2sum empty" b2sum ''
stdin_cmp "b2sum abc" b2sum abc
stdin_cmp "b2sum short" b2sum abc -l 256
stdin_cmp "b2sum tag" b2sum abc --tag
stdin_cmp "b2sum binary" b2sum abc -b
run_cmp "b2sum file" b2sum abc
stdin_cmp "basenc base64" basenc hello --base64
stdin_cmp "basenc base64url" basenc hello --base64url
stdin_cmp "basenc base32" basenc hello --base32
stdin_cmp "basenc base32hex" basenc hello --base32hex
stdin_cmp "basenc base16" basenc hello --base16
stdin_cmp "basenc base2msbf" basenc hello --base2msbf
stdin_cmp "basenc base2lsbf" basenc hello --base2lsbf
stdin_cmp "basenc base58" basenc hello --base58
stdin_cmp "basenc z85" basenc abcd --z85
stdin_cmp "basenc base64 decode" basenc 'aGVsbG8=\n' -d --base64
stdin_cmp "basenc base16 wrap" basenc 'abcdefghijklmnopqrstuvwxyz0123456789' --base16 -w 10
stdin_cmp "basenc bad" basenc '!!!!' -d --base64
run_cmp "basenc no encoding" basenc
run_cmp "runcon current" runcon
run_cmp "runcon missing" runcon true
run_cmp "runcon true" runcon -t unconfined_t true
run_cmp "runcon bad" runcon -t tmp_t true
run_cmp "chcon missing" chcon
stdin_cmp "numfmt si" numfmt '1234\n' --to=si
stdin_cmp "numfmt iec" numfmt '1234\n' --to=iec
stdin_cmp "numfmt iec-i" numfmt '1234\n' --to=iec-i
stdin_cmp "numfmt from si" numfmt '1K\n1.5K\n' --from=si
stdin_cmp "numfmt from iec-i" numfmt '1Ki\n' --from=iec-i
stdin_cmp "numfmt round" numfmt '1024\n' --to=si --round=nearest
stdin_cmp "numfmt format" numfmt '1024\n' --to=si --format=%.2f
stdin_cmp "numfmt format width" numfmt '1000\n' --format=%10f
stdin_cmp "numfmt grouping" numfmt '1234567\n' --grouping
stdin_cmp "numfmt padding" numfmt '1000\n' --to=si --padding=8
stdin_cmp "numfmt suffix" numfmt '1000\n' --to=si --suffix=B
stdin_cmp "numfmt fields" numfmt 'a 1000\nb 2000\n' --to=si --field=2
stdin_cmp "numfmt delimiter" numfmt 'a:1000:b\n' --to=si --delimiter=: --field=2
stdin_cmp "numfmt header" numfmt 'head\n1000\n' --to=si --header
stdin_cmp "numfmt invalid ignore" numfmt 'abc\n' --invalid=ignore
stdin_cmp "numfmt invalid warn" numfmt 'abc\n' --invalid=warn
run_cmp "numfmt abort" numfmt abc
run_cmp "numfmt bad unit" numfmt --to=auto 1234
run_cmp "dircolors default sh" dircolors -b
run_cmp "dircolors default csh" dircolors -c
run_cmp "dircolors print database" dircolors -p
printf 'RESET 0\nNORMAL 00\nDIR 01;34\nLINK target\n.tar 01;31\n.foo 31\n*.bar 32\n' > dcfg
run_cmp "dircolors custom sh" dircolors -b dcfg
run_cmp "dircolors custom csh" dircolors -c dcfg
run_cmp "dircolors missing" dircolors -b no_such_dircolors_file
stdin_cmp "ptx default" ptx 'hello world\nfoo bar\n'
stdin_cmp "ptx fold" ptx 'Beta alpha\n' -f
stdin_cmp "ptx typeset" ptx 'one two three\n' -t
stdin_cmp "ptx auto ref" ptx 'hello world\nfoo bar\n' -A
stdin_cmp "ptx gap" ptx 'hello world\nfoo bar\n' -g 1
stdin_cmp "ptx width 60" ptx 'hello world\nfoo bar\n' -w 60
printf 'hello world\nfoo bar\n' > ptx.in
run_cmp "ptx file" ptx ptx.in
run_cmp "ptx file auto ref" ptx -A ptx.in
run_cmp "ptx missing" ptx no_such_ptx_file
printf 'R1 alpha beta gamma\n' > ptx.ref
run_cmp "ptx refs" ptx -r ptx.ref
run_cmp "ptx refs right" ptx -r -R ptx.ref
run_cmp "ptx auto ref right" ptx -A -R ptx.in
run_cmp "ptx roff" ptx -O ptx.in
run_cmp "ptx tex" ptx -T ptx.in
run_cmp "ptx roff macro" ptx -O -M ZZ ptx.in
run_cmp "ptx tex auto ref" ptx -T -A ptx.in
printf 'foo\n' > ptx.only
run_cmp "ptx only list" ptx -o ptx.only ptx.in
run_cmp "ptx ignore list" ptx -i ptx.only ptx.in
run_cmp "ptx ignore missing" ptx -i no_such_ptx_list ptx.in
printf 'say "hi" now\n' > ptx.punct
run_cmp "ptx punctuation" ptx ptx.punct
run_cmp "ptx punctuation roff" ptx -O ptx.punct
run_cmp "ptx punctuation tex" ptx -T ptx.punct
printf 'hello   world\tfoo\n' > ptx.space
run_cmp "ptx spaces" ptx ptx.space
run_cmp "ptx spaces tex" ptx -T ptx.space
printf 'one two.\nthree four\n' > ptx.sent
run_cmp "ptx sentence split" ptx ptx.sent
run_cmp "ptx sentence split roff" ptx -O ptx.sent
printf 'a$b x &d #e _f {g} h\\i\n' > ptx.texchars
run_cmp "ptx tex escapes" ptx -T ptx.texchars
printf 'one two. three\n' > ptx.words
run_cmp "ptx sentence regexp" ptx -S two ptx.words
run_cmp "ptx sentence regexp empty" ptx -S '' ptx.words
printf 'one two.three\n' > ptx.dot
run_cmp "ptx sentence regexp dot" ptx -S '\.' ptx.dot
run_cmp "ptx word regexp char" ptx -W a ptx.in
run_cmp "ptx word regexp word" ptx -W beta ptx.in
run_cmp "ptx word regexp empty" ptx -W '' ptx.in
printf 'a\n' > ptx.break
run_cmp "ptx break file char" ptx -b ptx.break ptx.in
printf ' \n' > ptx.breakws
run_cmp "ptx break file space" ptx -b ptx.breakws ptx.in
stdin_cmp "ptx narrow width 16" ptx 'a b c d e f g\n' -w 16
stdin_cmp "ptx narrow width 24" ptx 'alpha beta gamma delta epsilon\n' -w 24
stdin_cmp "ptx narrow width 10" ptx 'a b c d e f g\n' -w 10
stdin_cmp "ptx narrow empty flag" ptx 'a b c d e f g\n' -w 16 -F ''
stdin_cmp "ptx narrow long empty flag" ptx 'alpha beta gamma delta epsilon\n' -w 30 -F ''
stdin_cmp "ptx long flag" ptx 'a b c d e f g\n' -w 24 -F '::'
stdin_cmp "ptx three char flag" ptx 'alpha beta gamma delta epsilon\n' -w 24 -F '...'
stdin_cmp "ptx narrow refs" ptx 'a b c d e f g\n' -w 12 -r
stdin_cmp "ptx narrow auto refs" ptx 'a b c d e f g\n' -w 12 -A
stdin_cmp "ptx narrow right refs" ptx 'a b c d e f g\n' -w 10 -A -R
stdin_cmp "ptx narrow roff" ptx 'the quick brown fox jumps over the lazy dog\n' -w 40 -O
stdin_cmp "ptx narrow tex" ptx 'the quick brown fox jumps over the lazy dog\n' -w 40 -T
stdin_cmp "ptx traditional" ptx 'alpha beta gamma delta epsilon\n' -G
stdin_cmp "ptx traditional roff narrow" ptx 'the quick brown fox jumps over the lazy dog\n' -G -O -w 40
stdin_cmp "ptx traditional tex narrow" ptx 'the quick brown fox jumps over the lazy dog\n' -G -T -w 40
stdin_cmp "ptx traditional empty flag" ptx 'a b c d e f g\n' -G -w 20 -F ''
stdin_cmp "ptx traditional three char flag" ptx 'alpha beta gamma delta epsilon\n' -G -w 30 -F '...'
stdin_cmp "ptx invalid width zero" ptx 'a b\n' -w 0
stdin_cmp "ptx invalid gap zero" ptx 'a b\n' -g 0
stdin_cmp "ptx invalid sentence regexp" ptx 'a b\n' -S 'x*'
printf 'alpha beta gamma delta epsilon\n' > ptx.gin
if ref=$(ref_cmd ptx); then
    LC_ALL=C "$BIN/ptx" -G ptx.gin ptx.gout >/dev/null 2>&1; os=$?
    LC_ALL=C "$ref" -G ptx.gin ptx.gref >/dev/null 2>&1; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ptx.gout ptx.gref; then ok; else bad "ptx traditional output file (status $os/$rs)"; fi
else skipped; fi
stdin_cmp "sort version" sort '10\n2\n1.2\n1.10\n' -V
stdin_cmp "sort version reverse" sort '10\n2\n1.2\n1.10\n' -V -r
stdin_cmp "uniq ignore case" uniq 'a\nA\na\nb\nB\n' -i
stdin_cmp "uniq all repeated" uniq 'a\na\nb\nb\nb\nc\n' -D
stdin_cmp "uniq all repeated prepend" uniq 'a\na\nb\nb\nb\nc\n' --all-repeated=prepend
stdin_cmp "uniq all repeated separate" uniq 'a\na\nb\nb\nb\nc\n' --all-repeated=separate
stdin_cmp "cat -n" cat 'a\n\nb\n' -n
stdin_cmp "cat -b" cat 'a\n\nb\n' -b
stdin_cmp "cat -A" cat 'a\n\nb\tc\n' -A
printf 'a\nb\n' > hd1; printf 'c\n' > hd2
run_cmp "head -q" head -q hd1 hd2
run_cmp "head -v" head -v hd1
run_cmp "uname -a" uname -a
run_cmp "date iso" date -u -d @0 --iso-8601=seconds
run_cmp "date rfc3339" date -u -d @0 --rfc-3339=ns
run_cmp "date rfc email" date -u -d @0 --rfc-email
run_cmp "date -d iso" date -u -d '2020-01-02 03:04:05' '+%Y-%m-%d %H:%M:%S'
run_cmp "date -d epoch" date -u -d '@0' '+%Y-%m-%d %H:%M:%S'
run_cmp "date -d invalid" date -d notadate
printf 'abcde' > sp.in
if ref=$(ref_cmd split); then
    rm -rf o_sp r_sp; mkdir o_sp r_sp
    (cd o_sp && LC_ALL=C "$BIN/split" -n 3 ../sp.in p); os=$?
    (cd r_sp && LC_ALL=C "$ref" -n 3 ../sp.in p); rs=$?
    if [ "$os" = "$rs" ] && diff -r o_sp r_sp >/dev/null; then ok; else bad "split -n 3 (status $os/$rs)"; fi
    os=$(printf 'abcde' | LC_ALL=C "$BIN/split" -n 2/3 -); os=$?
    rs=$(printf 'abcde' | LC_ALL=C "$ref" -n 2/3 -); rs=$?
    if [ "$os" = "$rs" ]; then ok; else bad "split -n 2/3 (status $os/$rs)"; fi
else skipped; fi
if ref=$(ref_cmd cp); then
    rm -rf cp_src cp_o cp_r; mkdir -p cp_src/a/b cp_o cp_r; printf hi > cp_src/a/b/f
    LC_ALL=C "$BIN/cp" --parents cp_src/a/b/f cp_o 2>/dev/null; os=$?
    LC_ALL=C "$ref" --parents cp_src/a/b/f cp_r 2>/dev/null; rs=$?
    if [ "$os" = "$rs" ] && cmp -s cp_o/cp_src/a/b/f cp_r/cp_src/a/b/f; then ok; else bad "cp --parents (status $os/$rs)"; fi
else skipped; fi
mkdir -p colord; : > colord/x.tar
if ref=$(ref_cmd ls); then
    LS_COLORS='di=31:*.tar=35:ln=32:ex=33:or=36' LC_ALL=C "$BIN/ls" --color=always -1 colord > ours.out; os=$?
    LS_COLORS='di=31:*.tar=35:ln=32:ex=33:or=36' LC_ALL=C "$ref" --color=always -1 colord > ref.out; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok; else bad "ls --color always (status $os/$rs)"; fi
else skipped; fi
stdin_cmp "fmt tab width" fmt '\tone two three four five six seven\n\tsecond line here\n' -w 20
stdin_cmp "fmt tagged tab" fmt '\tone two three four five six seven\n\tsecond line here\n' -t -w 20
stdin_cmp "fmt internal tab" fmt 'hello\tworld this is a test\n  indented line with words\n' -w 20
stdin_cmp "od f8" od '0123456789abcdef' -t f8
stdin_cmp "od x1z" od 'Hello world\n' -t x1z
stdin_cmp "od x1 c" od 'Hello world\n' -t x1 -t c
stdin_cmp "od x2 c" od 'Hello world\n' -t x2 -t c
stdin_cmp "od f4 x1" od 'Hello world\n' -t f4 -t x1
stdin_cmp "od f4 x1z" od 'Hello world\n' -t f4 -t x1z
mkdir -p lsdiff; : > lsdiff/a; ln -s a lsdiff/l; ln -s missing lsdiff/b; mkdir lsdiff/d; chmod +x lsdiff/a
run_cmp "ls -l" ls -l lsdiff
run_cmp "pinky -l root" pinky -l root
run_cmp "pinky root" pinky root
run_cmp "pinky -l" pinky -l
stdin_cmp "shuf zero" shuf 'a\nb\nc\n' --random-source=/dev/zero
stdin_cmp "shuf zero -n" shuf 'a\nb\nc\nd\ne\n' --random-source=/dev/zero -n 3
stdin_cmp "shuf echo" shuf '' --random-source=/dev/zero -e x y z
stdin_cmp "shuf range" shuf '' --random-source=/dev/zero -i 1-5
stdin_cmp "shuf range -n" shuf '' --random-source=/dev/zero -i 1-5 -n 2
stdin_cmp "shuf repeat" shuf '' --random-source=/dev/zero -r -n 4 -e a b
run_cmp "arch" arch
run_cmp "arch extra" arch extra
stdin_cmp "tac lines" tac 'a\nb\nc\n'
stdin_cmp "tac before" tac 'a\nb\n' -b
stdin_cmp "tac sep" tac 'aXXbXXcXX' -s XX
stdin_cmp "tac sep before" tac 'aXXbXXcXX' -s XX -b
stdin_cmp "tac regex" tac 'a12b34c' -r -s '[0-9][0-9]'
run_cmp "dir -1" dir -1
run_cmp "vdir -1" vdir -1
run_cmp "printenv FOO" printenv ZOFOO
run_cmp "nproc" nproc
run_cmp "hostname -s" hostname -s
run_cmp "whoami" whoami
run_cmp "groups" groups
# users: GNU users on this host also adds systemd login records, while our
# tool reads the utmp file like who; this difference is platform-specific.
run_cmp "basename multiple" basename -a /a/b /x/c
run_cmp "basename suffix" basename -s .txt /a/b.txt /x/c.txt
run_cmp "dirname zero" dirname -z /a/b
run_cmp "env ignore" env --ignore-environment FOO=bar /usr/bin/printenv FOO
run_cmp "env unset" env --unset=FOO FOO=bar /usr/bin/printenv FOO
run_cmp "env split" env --split-string 'FOO=bar /usr/bin/printenv FOO'
printf abc > hashf
run_cmp "md5sum zero" md5sum --zero hashf
run_cmp "sha256sum zero" sha256sum --zero hashf
run_cmp "md5sum tag" md5sum --tag hashf
printf 'abc\ndef\n' > cfa; printf 'abx\ndef\n' > cfb
run_cmp "cmp -l" cmp -l cfa cfb
run_cmp "cmp -b" cmp -b cfa cfb
run_cmp "cmp -n" cmp -n1 cfa cfb
run_cmp "cmp -i" cmp -i1:1 cfa cfb
printf 'a b\nab\tcd\n' > wf
run_cmp "wc -L" wc -L wf
run_cmp "wc --total=only" wc --total=only wf
run_cmp "wc -cmlwL" wc -cmlwL wf
ln -sf abc rla; ln -sf rla rlb
run_cmp "readlink -f" readlink -f rlb
run_cmp "readlink -e" readlink -e rlb
run_cmp "realpath -m missing" realpath -m no_such_path_xyz
run_cmp "realpath -s link" realpath -s rla
printf 'a:b:c\n' > cutf
run_cmp "cut complement" cut -d: --complement -f2 cutf
run_cmp "cut output delimiter" cut -d: -f1,3 --output-delimiter=, cutf
printf '\ta\n' > expf
run_cmp "expand initial" expand -i expf
run_cmp "stat format" stat -c '%a %s %F %n' abc
run_cmp "stat mode string" stat -c '%A %h %u %g' abc
run_cmp "stat -f size" stat -f -c '%s %S' .
run_cmp "stat missing" stat no_such_file

# truncate file-effect comparison
if ref=$(ref_cmd truncate); then
    for spec in 5 +2 -3 1K /300 %500; do
        : > o_t; : > r_t
        LC_ALL=C "$BIN/truncate" -s "$spec" o_t; os=$?
        LC_ALL=C "$ref" -s "$spec" r_t; rs=$?
        if [ "$os" = "$rs" ] && cmp -s o_t r_t; then ok
        else bad "truncate -s $spec (status $os/$rs size $(wc -c < o_t)/$(wc -c < r_t))"
        fi
    done
else
    skipped
fi

# install file-effect comparison
if ref=$(ref_cmd install); then
    printf 'data\n' > isrc
    "$BIN/install" -m 640 isrc o_inst; os=$?
    "$ref" -m 640 isrc r_inst; rs=$?
    if [ "$os" = "$rs" ] && cmp -s o_inst r_inst && [ "$(stat -c '%a' o_inst)" = "$(stat -c '%a' r_inst)" ]; then ok
    else bad "install copy (status $os/$rs)"
    fi
    "$BIN/install" -d -m 750 odir/sub; os=$?
    "$ref" -d -m 750 rdir/sub; rs=$?
    if [ "$os" = "$rs" ] && [ "$(stat -c '%a' odir/sub)" = "$(stat -c '%a' rdir/sub)" ]; then ok
    else bad "install -d (status $os/$rs)"
    fi
else
    skipped
fi

# mknod FIFO comparison
if ref=$(ref_cmd mknod); then
    "$BIN/mknod" -m 640 ofifo p; os=$?
    "$ref" -m 640 rfifo p; rs=$?
    if [ "$os" = "$rs" ] && [ "$(stat -c '%F %a' ofifo)" = "$(stat -c '%F %a' rfifo)" ]; then ok
    else bad "mknod fifo (status $os/$rs)"
    fi
else
    skipped
fi

# stdbuf output and status comparison
LIBSTDBUF=${CU_LIBSTDBUF:-$(dirname "$BIN")/libstdbuf.so}; if [ -f "$LIBSTDBUF" ] && ref=$(ref_cmd stdbuf); then
    printf 'hello\n' > sin
    LC_ALL=C "$BIN/stdbuf" -oL cat < sin > ours.out; os=$?
    LC_ALL=C "$ref" -oL cat < sin > ref.out; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok
    else bad "stdbuf -oL cat"
    fi
    "$BIN/stdbuf" -o X true > /dev/null 2>&1; os=$?
    "$ref" -o X true > /dev/null 2>&1; rs=$?
    if [ "$os" = "$rs" ]; then ok; else bad "stdbuf invalid mode (status $os/$rs)"; fi
else
    skipped
fi

# check mode: generate a list with our tool, check with both
if ref=$(ref_cmd md5sum); then
    LC_ALL=C "$BIN/md5sum" abc > list.md5
    LC_ALL=C "$BIN/md5sum" -c list.md5 > ours.out; os=$?
    LC_ALL=C "$ref" -c list.md5 > ref.out; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok
    else bad "md5sum -c check (status $os/$rs)"
    fi
else
    skipped
fi

# shred file-effect comparison with deterministic random source.
if ref=$(ref_cmd shred); then
    printf 'secretdata' > o_shred; printf 'secretdata' > r_shred
    "$BIN/shred" --random-source=/dev/zero -n 1 o_shred; os=$?
    "$ref" --random-source=/dev/zero -n 1 r_shred; rs=$?
    if [ "$os" = "$rs" ] && cmp -s o_shred r_shred; then ok
    else bad "shred default overwrite (status $os/$rs size $(wc -c < o_shred)/$(wc -c < r_shred))"; fi
    printf 'abcde' > o_shred; printf 'abcde' > r_shred
    "$BIN/shred" --random-source=/dev/zero -s 3 -n 1 -z o_shred; os=$?
    "$ref" --random-source=/dev/zero -s 3 -n 1 -z r_shred; rs=$?
    if [ "$os" = "$rs" ] && cmp -s o_shred r_shred; then ok
    else bad "shred fixed size (status $os/$rs)"; fi
    printf 'x' > o_shred; printf 'x' > r_shred
    "$BIN/shred" --random-source=/dev/zero -n 1 -z -u o_shred; os=$?
    "$ref" --random-source=/dev/zero -n 1 -z -u r_shred; rs=$?
    if [ "$os" = "$rs" ] && [ ! -e o_shred ] && [ ! -e r_shred ]; then ok
    else bad "shred remove (status $os/$rs)"; fi
else
    skipped
fi

# b2sum check comparison.
if ref=$(ref_cmd b2sum); then
    LC_ALL=C "$BIN/b2sum" abc > list.b2
    LC_ALL=C "$BIN/b2sum" -c list.b2 > ours.out; os=$?
    LC_ALL=C "$ref" -c list.b2 > ref.out; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok
    else bad "b2sum -c check (status $os/$rs)"; fi
else
    skipped
fi

# chcon SELinux context file-effect comparison.
if ref=$(ref_cmd chcon) && command -v python3 >/dev/null 2>&1 && [ -d /sys/fs/selinux ]; then
    ctx() { python3 -c 'import os,sys; print(os.getxattr(sys.argv[1], "security.selinux").rstrip(b"\x00").decode())' "$1"; }
    : > ch_o; : > ch_r
    "$BIN/chcon" -t tmp_t ch_o; os=$?
    "$ref" -t tmp_t ch_r; rs=$?
    co=$(ctx ch_o); cr=$(ctx ch_r)
    if [ "$os" = "$rs" ] && [ "$co" = "$cr" ]; then ok
    else bad "chcon -t (status $os/$rs ctx [$co]/[$cr])"; fi
    "$BIN/chcon" --reference=ch_o ch_r; os=$?
    "$ref" --reference=ch_r ch_o; rs=$?
    co=$(ctx ch_o); cr=$(ctx ch_r)
    if [ "$os" = "$rs" ] && [ "$co" = "$cr" ]; then ok
    else bad "chcon --reference (status $os/$rs ctx [$co]/[$cr])"; fi
else
    skipped; skipped
fi

# BSD-profile extra utilities compared with the host utility when present.
# These commands are not GNU coreutils, so use the host command directly.
stdin_any() {
    desc=$1; tool=$2; input=$3; shift 3
    ref=$(command -v "$tool" 2>/dev/null) || { skipped; return; }
    printf '%b' "$input" | LC_ALL=C "$BIN/$tool" "$@" > ours.out 2>/dev/null; os=$?
    printf '%b' "$input" | LC_ALL=C "$ref" "$@" > ref.out 2>/dev/null; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok
    else bad "$desc (status ours=$os ref=$rs; ours=[$(cat ours.out | tr '\n' '|')] ref=[$(cat ref.out | tr '\n' '|')])"
    fi
}
run_any() {
    desc=$1; tool=$2; shift 2
    ref=$(command -v "$tool" 2>/dev/null) || { skipped; return; }
    LC_ALL=C "$BIN/$tool" "$@" > ours.out 2>/dev/null; os=$?
    LC_ALL=C "$ref" "$@" > ref.out 2>/dev/null; rs=$?
    if [ "$os" = "$rs" ] && cmp -s ours.out ref.out; then ok
    else bad "$desc (status ours=$os ref=$rs; ours=[$(cat ours.out | tr '\n' '|')] ref=[$(cat ref.out | tr '\n' '|')])"
    fi
}
stdin_any "rev" rev 'abc\ndef\n'
stdin_any "rev -0" rev 'abc\0def\0' -0
stdin_any "colrm" colrm 'abcdef\nxyz\n' 2 4
stdin_any "col plain" col 'hello\nworld\n'
stdin_any "col -x tab" col 'a\tb\n' -x
stdin_any "col -b overstrike" col 'a\b_\bb\n' -b
stdin_any "col -h spaces" col 'a       b\n' -h
stdin_any "col -x -h conflict" col 'a\tb\n' -x -h
stdin_any "col carriage return" col 'abc\rX\n'
stdin_any "col escape bracket" col 'a\033[31mb\n'
stdin_any "col preserve overstrike" col 'a\b_\bb\n'
stdin_any "colcrt" colcrt 'hello\nworld\n'
stdin_any "colcrt underline" colcrt 'a_\bb\n'
stdin_any "colcrt no underline" colcrt 'a_\bb\n' -
stdin_any "colcrt half lines" colcrt 'a\nb\n' -2
stdin_any "ul plain" ul 'hello\nworld\n'
stdin_any "column table" column 'a\tb\tc\n1\t2\t3\nlong\tx\ty\n' -t -s "$(printf '\t')"
stdin_any "column table empty" column 'a b\nlonger c\n\nz d\n' -t
stdin_any "column table keep empty" column 'a b\nlonger c\n\nz d\n' -t -L
stdin_any "column table out sep" column 'a b\nlonger c\nz d\n' -t -o '||'
stdin_any "column list tabs" column 'a\nb\nc\nd\n' -c 20
stdin_any "column list fillrows" column 'a\nbb\nccc\ndddd\n' -c 20 -x
stdin_any "hexdump -C" hexdump 'hello\n' -C
stdin_any "hexdump -x" hexdump 'hello\n' -x
stdin_any "hexdump -b" hexdump 'hello\n' -b
stdin_any "hexdump -c" hexdump 'hello\n' -c
stdin_any "hexdump -d" hexdump 'hello\n' -d
stdin_any "hexdump -o" hexdump 'hello\n' -o
stdin_any "hexdump -X" hexdump 'hello\n' -X
stdin_any "hexdump -e bytes" hexdump 'hello\n' -e '16/1 "%02x " "\n"'
stdin_any "hexdump -e address word" hexdump 'hello\n' -e '"%08.8_ax  " 8/1 "%02x " "\n"'
stdin_any "hexdump -e printable" hexdump 'hello\n' -e '16/1 "%_p" "\n"'
stdin_any "hexdump -e chars" hexdump 'hello\n' -e '4/1 "%_c " "\n"'
stdin_any "hexdump -e named" hexdump 'hello\n' -e '8/1 "%3_u " "\n"'
stdin_any "hexdump -e squeeze" hexdump 'hello\n' -e '1/1 "%02x" "\n"'
stdin_any "hexdump -e multiple" hexdump 'hello\n' -e '1/1 "%02x "' -e '"\n"'
printf '%s\n' '"%08.8_ax  " 8/1 "%02x " "\n"' > hfmt
printf 'hello\n' > hexin
run_any "hexdump -f format" hexdump -f hfmt hexin
printf 'a\nab\nabc\nb\n' > lookf
run_any "look" look a lookf
run_any "look -f" look -f A lookf
run_any "look terminate" look -t : ab lookf
run_any "look terminate no match" look -t : ab:cd lookf

printf 'extra-diff: passed %d, failed %d, skipped %d\n' "$pass" "$fail" "$skip"
[ "$fail" -eq 0 ]
