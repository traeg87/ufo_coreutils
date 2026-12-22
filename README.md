# ufo_coreutils

A clean-room implementation of the POSIX.1-2024 (IEEE Std 1003.1-2024, Issue 8)
`coreutils` subset, written in portable C17 plus POSIX interfaces. No GNU coreutils
source was copied; behavior was written from the POSIX utility definitions and checked
against host tools as a black box.

**Scope:** 66 POSIX.1-2024 utilities that are also GNU coreutils programs, plus `[`
as an alias of `test` (67 executables), 23 non-POSIX utilities common to GNU
coreutils and the FreeBSD base system, and 18 GNU-profile compatibility commands
from the drop-in plan (`arch`, `dir`, `vdir`, `tac`, `base64`, `base32`,
`hostid`, `factor`, `shuf`, `b2sum`, `shred`, `pinky`, `basenc`, `chcon`, `runcon`,
`numfmt`, `dircolors`, `ptx`), and 9 BSD-profile tools (`col`, `colcrt`,
`colrm`, `column`, `hexdump`, `look`, `rev`, `ul`, `wall`), for 117 executables in total. GNU-only tools, BSD extras, and GNU extensions are added only under
`docs/PLAN-DROPIN.md`; the original POSIX scope remains unchanged. `mknod` is
included with the extra utilities even though POSIX.1-2024 removed it. See
`docs/PLAN-EXTRA-UTILITIES.md` and `docs/PLAN-DROPIN.md` for the white-room and
black-room plans.

License: MIT (see `LICENSE`).

## Building

Requirements: a C17 compiler and a POSIX shell. No third-party libraries.

```sh
./configure          # probes feature macros, writes config.mk (default is posix)
./configure --profile=gnu   # optional GNU profile
./configure --profile=bsd   # optional BSD profile
sh ./build.sh        # or just: make
```

The build creates `build/libcu.a` and one executable per utility in `build/bin/`.
`test` is copied to `build/bin/[` after the build.

Select the output format with `--format`:

```sh
sh ./build.sh --format=elf64    # 64-bit ELF (default, build/)
sh ./build.sh --format=elf32    # 32-bit ELF (build32/, uses CC32 rules)
sh ./build.sh --format=fatelf   # FatELF with 64-bit and 32-bit ELF (build-fat/)
sh ./build.sh --format=fatelf --profile=bsd --out=my-fat-tree
```

The short names `64`, `32`, and `fat` are also accepted. The `elf32` and
`fatelf` formats use the same 32-bit compiler selection as `build-32.sh`
(`CC32`, `.toolchains/i686-musl-gcc`, or `cc -m32`). The FatELF build creates
`build-fat/bin/` with one FatELF file per utility. Each file has an ELF64
record and an ELF32 record, aligned to 4096 bytes. The `build-fat/fatelf`
helper can check or extract it:

```sh
build-fat/fatelf verify build-fat/bin/cat
build-fat/fatelf extract build-fat/bin/cat 64 /tmp/cat64
build-fat/fatelf extract build-fat/bin/cat 32 /tmp/cat32
```

Linux does not run FatELF files directly. Extract the ELF for the host class,
or use a FatELF loader. `sh tests/fatelf.sh` checks the build format option.

Useful variables:

```sh
CC=clang sh ./configure
WERROR=1 sh ./build.sh          # treat warnings as errors
make check                      # build if needed, then run run/edge/fuzz/traceability
make differential               # compare with host reference tools
make install PREFIX=/usr/local  # install build/bin/* and man pages (supports DESTDIR)
```

To build against the sibling alibc library (`../lib-c`):

```sh
sh ./build-alibc.sh                              # uses ../lib-c
ALIBC_DIR=/path/to/lib-c sh ./build-alibc.sh     # or: make alibc ALIBC_DIR=/path/to/lib-c
```

The alibc build uses `compat/alibc_compat.h` and `compat/alibc_compat.c`. They map
standard POSIX names to the `alibc_*` functions that alibc implements. APIs that
alibc does not implement (stdio streams, stat details, passwd/group, utmp,
statvfs, signals, termios, regex, locale/wchar, and time zones) stay with the
system libc.

## Testing

`tests/run.sh` is a POSIX `sh` smoke/regression suite (440 assertions). It uses
POSIX shell syntax and runs on the freshly built binaries in `build/bin/`. It covers
all 66 POSIX utilities plus `[`: basic output, options, missing files, usage errors,
write errors (`/dev/full`), permissions (skipped when root), SIGPIPE, NUL bytes,
UTF-8 and invalid-byte filenames, time zones, symlink cycles, larger files, and
terminal checks via a pty when `python3` is available.

Additional harnesses:

- `tests/extra.sh`: white-room tests for the 23 extra utilities (`yes`, `printenv`,
  `nproc`, `hostname`, `groups`, `whoami`, `users`, `sum`, `mktemp`, `seq`, `fmt`,
  `truncate`, `stat`, `install`, `mknod`, `chroot`, the six `*sum` digest tools, and
  `stdbuf`).
- `tests/extra-diff.sh`: black-room comparison of the extra utilities with host GNU
  tools; skips a tool when its reference is not available.
- `tests/edge.sh`: empty/no-newline inputs, `--` and dash names, invalid numbers,
  closed stdin/stdout, very long lines, hard links, FIFOs, deep trees,
  `RLIMIT_FSIZE`, and unset environment variables.
- `tests/fuzz.sh`: deterministic malformed-argument checks for mode strings, `dd`
  operands, `od` formats, `date` formats, `test`/`expr`, `tr`, `sort -k`, `split`,
  `csplit`, `pr`, `nl`, `head`, `cut`, and `expand` (434 cases).
- `tests/differential.sh`: compares stdout, status, and file effects with host
  reference tools; triage is in `docs/DIFFERENTIAL.md`.
- `tests/traceability.sh`: checks that all 117 utilities have checklists with five
  requirement groups, no build-only placeholders, and a manual page.
- `tests/dropin.sh`: checks shared long options, `--help`, `--version`, prefix
  matching, and the profile setting in both profiles.
- `tests/profile.sh`: checks behavior that differs between the GNU and BSD profiles.
- `tests/package.sh`: installs into a temporary root and checks all programs and
  manual pages.
- `tests/manifest.sh`: builds the GNU/BSD drop-in gap manifest. Use `--write` to
  update `docs/DROPIN-MANIFEST.md`.
- `tests/bench.py`: development benchmark for the streaming paths; results are in
  `docs/PERFORMANCE.md`.

```sh
make check
# or: sh tests/run.sh
```

Local verification on Fedora Linux (gcc 16.2.1, glibc): `WERROR=1 sh ./build.sh`,
`sh tests/run.sh` (440/440), `sh tests/edge.sh` (90/90), `sh tests/fuzz.sh`
(434/434), `sh tests/traceability.sh` (117 utilities, 585 rows),
`sh tests/extra.sh` (105/105), `sh tests/dropin.sh` (348 GNU, 346 BSD),
`sh tests/profile.sh` (4 GNU, 13 BSD), `sh tests/extra-diff.sh` (276 passed,
5 skipped), `sh tests/differential.sh` (129/129), and `sh tests/package.sh`
(117 programs, 355 checks) pass. An ASan/UBSan build with leak detection also
passes `tests/run.sh`, `tests/edge.sh`, `tests/fuzz.sh`, and `tests/extra.sh`.
A separate local check read and seeked a 3 GiB sparse file with `stat`, `wc`,
`head`, `tail`, `dd`, and `du` (`sh tests/largefile.sh`, 21/21). `sh
./setup-32-toolchain.sh` installs a local i686 Linux musl cross toolchain
under `.toolchains/`; `sh tests/32bit.sh` builds and tests the separate
`build32/` tree with it (`147/0`), and `sh package-32.sh` creates
`out/ufo-coreutils-32/` (116 ELF32 utilities). `sh ./setup-32-glibc.sh`
installs a local i686 glibc sysroot with the 32-bit ASan/UBSan runtime, and
`sh tests/32bit-sanitizer.sh` builds and tests the sanitizer tree
(`136/0`). See `docs/32BIT-REPORT.md`. The CI workflow in
`.github/workflows/ci.yml` runs the suite on Linux gcc/clang, 32-bit, arm64, musl,
sanitizers, macOS, FreeBSD, NetBSD, OpenBSD and big-endian s390x via qemu-user;
all eleven jobs pass at the 1.0 release. See `CONFORMANCE.md` for exactly what is
and is not verified.

## Documentation

- `docs/PLAN-DROPIN.md`: plan for GNU and BSD drop-in compatibility.
- `docs/PLAN-32BIT.md`: 32-bit build plan, scripts, and separate package.
- `docs/32BIT-REPORT.md`: 32-bit ABI, test, skip, and package report.
- `docs/DROPIN-MANIFEST.md`: generated baseline gap manifest.
- `docs/REPORT-GNU.md` and `docs/REPORT-BSD.md`: profile status reports.
- `CONFORMANCE.md`: overall verification status, what was checked, what was not.
- `docs/conformance/`: one requirement-group checklist per utility (67 files).
- `docs/DECISIONS.md`: POSIX-permitted choices and implementation notes.
- `docs/DIFFERENTIAL.md`: host-tool comparison triage list.
- `docs/PERFORMANCE.md`: streaming-path measurements and changes.
- `PORTABILITY.md`: feature probes and platform-specific code.
- `EXTENSIONS.md`: extensions policy and post-1.0 backlog.
- `man/`: one manual page per utility (67 pages, installed by `make install`).

## Utilities

All utilities accept POSIX options before operands, use `getopt` (no GNU
`getopt_long`), print diagnostics to standard error, and return POSIX exit statuses.

`[`, `basename`, `cat`, `chgrp`, `chmod`, `chown`, `cksum`, `cmp`, `comm`, `cp`, `cut`,
`date`, `dirname`, `du`, `env`, `expand`, `expr`, `false`, `fold`, `head`, `id`, `join`,
`kill`, `link`, `ln`, `logname`, `mkdir`, `mkfifo`, `mv`, `nice`, `nohup`, `paste`,
`pathchk`, `pwd`, `readlink`, `realpath`, `rm`, `rmdir`, `sleep`, `split`, `sync`,
`tee`, `test`, `timeout`, `touch`, `tr`, `true`, `tsort`, `tty`, `uname`, `unexpand`,
`uniq`, `unlink`, `wc`.

Extra utilities common to GNU coreutils and BSD: `chroot`, `fmt`, `groups`,
`hostname`, `install`, `md5sum`, `mknod`, `mktemp`, `nproc`, `printenv`, `seq`,
`sha1sum`, `sha224sum`, `sha256sum`, `sha384sum`, `sha512sum`, `stat`, `stdbuf`,
`sum`, `truncate`, `users`, `whoami`, `yes`.

The full set of 66 POSIX utilities plus `[` and the 23 extra utilities is implemented. Implementation notes for
the larger utilities:

| Utility | Notes |
| --- | --- |
| `chgrp`, `chown` | `-h`, `-R`, `-H`, `-L`, `-P`; recursive symlink handling with visited-directory cycle detection. |
| `csplit` | Line numbers, `/BRE/` and `%BRE%` with offsets, `{n}`/`{*}` repeat operands; escaped delimiters. `%BRE%` follows observed GNU behaviour (text before the split point is discarded). |
| `date` | `-u`, `+format`, and the XSI date-setting operand. |
| `dd` | `if of bs ibs obs cbs count skip seek conv=` with `lcase ucase swab notrunc noerror sync excl nocreat block unblock ascii ebcdic ibm`. EBCDIC/ASCII conversion uses static tables. Statistics text is close to common practice but not byte-identical. |
| `df` | `-k`, `-P` (portable one-line format), `-t` (adds total space). Uses `statvfs`; default output includes free inodes. |
| `echo` | Implements `-n` and the XSI backslash escapes (`\a \b \c \f \n \r \t \v \\ \0nnn`). |
| `ln` | `-f`, `-s`, `-L`, `-P`; default physical for hard links. `-i` is an extension. |
| `ls` | POSIX options `-a -A -1 -C -x -m -d -R -r -t -S -s -i -F -p -n -g -o -q -f -k -H -L -u -c`. Column layout uses locale display widths (`wcwidth`) and terminal width or `COLUMNS`; long-format device numbers decode `dev_t` portably. |
| `nl` | `-p -b -d -f -h -i -l -n -s -v -w`; `-l` groups consecutive blank lines when numbering all lines. |
| `od` | `-A`, `-t` types (`a c d f o u x` with sizes), `-j`, `-N`, `-v`, `-w`, and legacy `-a -b -c -d -f -i -o -s -x`. Spacing matches common GNU output for the tested options. XSI `[+]offset[.][b]` operands are accepted. Float formatting and `-a` output for bytes above 0x7f are implementation formatting choices. |
| `pr` | `+page`, `-h -l -t -w -o -n -s -a -d -f/-F -m -column -e -i -r`; header/trailer layout, form feeds, tab expansion/compression and multi-column layout. |
| `printf` | Core `%`-conversions and escapes, `%b` with `\0nnn` escapes, character constants, width/precision including `*`. Unsupported length modifiers are ignored. |
| `sort` | `-b -c -C -d -f -i -k -m -n -o -r -t -u` with `strcoll` collation. `-m` performs a streaming merge of sorted inputs. |
| `split` | `-a -b -l`; lowercase alphabetic suffixes. |
| `stty` | Termios flags, control characters, baud rates, `min`/`time`, `rows`/`cols`, and combination tokens `sane raw cooked evenp oddp parity ek`; `-a`, `-g` (this implementation's own round-trippable token format). Settings can be given in one operand or separate operands. Platform-specific control characters appear when defined. |
| `tail` | `-n`, `-c`, `+` and all-but-last forms, `-f`, `-r`; regular files are followed by polling, and `-f` on a pipe exits at EOF. |
| `touch` | `-a -c -m -r -t -d`; `-d` accepts the POSIX.1-2024 ISO 8601 form. |
| `who` | `utmpx`-based with `-a -b -d -H -l -m -p -q -r -s -T -t -u`; idle time from `/dev/<line>` access time; alternate utmp file uses `utmpxname()` where available. |

### Scope beyond POSIX

GNU extensions, long options, GNU-only utilities, and BSD extras are covered by
`docs/PLAN-DROPIN.md`, `EXTENSIONS.md`, and `docs/extra/`. Utilities outside the
GNU coreutils and BSD extra sets (such as `awk`, `sed`, `grep`, and `find`) are
not part of this project.

## Layout

```
PLAN.md          design and conformance plan
CONFORMANCE.md   verification status and honesty notes
PORTABILITY.md   portability rules and platform-specific code
docs/conformance/  per-utility requirement-group checklists
docs/DECISIONS.md  POSIX-permitted choices and implementation notes
docs/DIFFERENTIAL.md  host-tool comparison triage
docs/PERFORMANCE.md   benchmark method and results
EXTENSIONS.md    extensions policy and post-1.0 backlog
man/             one manual page per utility
tests/run.sh     POSIX sh smoke/regression suite (410 assertions)
tests/edge.sh    edge-case harness
tests/fuzz.sh    deterministic parser fuzz harness
tests/differential.sh  host-tool differential harness
tests/traceability.sh  checklist/manual-page traceability gate
tests/bench.py   development benchmark
configure        POSIX sh feature probe -> config.mk
build.sh         POSIX sh build (compile lib/*.c -> libcu.a, src/*.c -> build/bin/*)
Makefile         thin POSIX make wrapper
include/cu.h     shared library interface
lib/             shared code: errors, xalloc, I/O, numbers, modes, signals, users, time
src/<name>.c     one executable per utility
```
