# ufo_coreutils

A clean-room implementation of the POSIX.1-2024 (IEEE Std 1003.1-2024, Issue 8)
`coreutils` subset, written in portable C17 plus POSIX interfaces. No GNU coreutils
source was copied; behavior was written from the POSIX utility definitions and checked
against host tools as a black box.

**Scope:** 66 POSIX.1-2024 utilities that are also GNU coreutils programs, plus `[`
as an alias of `test` (67 executables). GNU-only tools and GNU extensions (`--help`,
`--version`, long options, etc.) are deliberately out of scope. `mknod` is excluded
because it was removed from POSIX.1-2024.

License: MIT (see `LICENSE`).

## Building

Requirements: a C17 compiler and a POSIX shell. No third-party libraries.

```sh
./configure          # probes feature macros, writes config.mk
sh ./build.sh        # or just: make
```

The build creates `build/libcu.a` and one executable per utility in `build/bin/`.
`test` is copied to `build/bin/[` after the build.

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

`tests/run.sh` is a POSIX `sh` smoke/regression suite (410 assertions). It uses
POSIX shell syntax and runs on the freshly built binaries in `build/bin/`. It covers
all 66 POSIX utilities plus `[`: basic output, options, missing files, usage errors,
write errors (`/dev/full`), permissions (skipped when root), SIGPIPE, NUL bytes,
UTF-8 and invalid-byte filenames, time zones, symlink cycles, larger files, and
terminal checks via a pty when `python3` is available.

Additional harnesses:

- `tests/edge.sh`: empty/no-newline inputs, `--` and dash names, invalid numbers,
  closed stdin/stdout, very long lines, hard links, FIFOs, deep trees,
  `RLIMIT_FSIZE`, and unset environment variables.
- `tests/fuzz.sh`: deterministic malformed-argument checks for mode strings, `dd`
  operands, `od` formats, `date` formats, `test`/`expr`, `tr`, `sort -k`, `split`,
  `csplit`, `pr`, `nl`, `head`, `cut`, and `expand` (434 cases).
- `tests/differential.sh`: compares stdout, status, and file effects with host
  reference tools; triage is in `docs/DIFFERENTIAL.md`.
- `tests/traceability.sh`: checks that all 67 utilities have checklists with five
  requirement groups, no build-only placeholders, and a manual page.
- `tests/bench.py`: development benchmark for the streaming paths; results are in
  `docs/PERFORMANCE.md`.

```sh
make check
# or: sh tests/run.sh
```

Local verification on Fedora Linux (gcc 16.2.1, glibc): `WERROR=1 sh ./build.sh`,
`sh tests/run.sh` (410/410), `sh tests/edge.sh` (62/62), `sh tests/fuzz.sh`
(434/434), `sh tests/traceability.sh` (67 utilities, 335 rows), and
`sh tests/differential.sh` (129/129) pass. An ASan/UBSan build with leak detection
also passes `tests/run.sh`. A separate local check read and seeked a 3 GiB sparse
file with `wc`, `head` and `tail`. The CI workflow in
`.github/workflows/ci.yml` runs the suite on Linux gcc/clang, 32-bit, arm64, musl,
sanitizers, macOS, FreeBSD, NetBSD, OpenBSD and big-endian s390x via qemu-user;
all eleven jobs pass at the 1.0 release. See `CONFORMANCE.md` for exactly what is
and is not verified.

## Documentation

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

The full set of 66 POSIX utilities plus `[` is implemented. Implementation notes for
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

### Not implemented

- GNU extensions (`--help`, `--version`, long options, `--color`, etc.) and POSIX
  utilities that are not part of GNU coreutils (awk, sed, grep, find, ...).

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
