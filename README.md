# ufo_coreutils

A clean-room implementation of the POSIX.1-2024 (IEEE Std 1003.1-2024, Issue 8)
`coreutils` subset, written in portable C17 plus POSIX interfaces. No GNU coreutils
source was copied; behaviour was written from the POSIX utility definitions and checked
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
make install PREFIX=/usr/local  # install build/bin/* (supports DESTDIR)
make check                      # build if needed, then run tests/run.sh
```

## Testing

`tests/run.sh` is a POSIX `sh` smoke/regression suite (106 assertions). It uses only
POSIX shell syntax and runs on the freshly built binaries in `build/bin/`.

```sh
make check
# or: sh tests/run.sh
```

Last verified locally: Fedora Linux, gcc 16.2.1, glibc, `WERROR=1 sh ./build.sh`
and `make check` pass (106/106). Other platforms in `.github/workflows/ci.yml` have
not been run yet. See `CONFORMANCE.md` for what is and is not verified.

## Utilities

All utilities accept POSIX options before operands, use `getopt`/`getopt_long`-free
code, print diagnostics to standard error, and return POSIX exit statuses.

### Implemented

`[`, `basename`, `cat`, `chgrp`, `chmod`, `chown`, `cksum`, `cmp`, `comm`, `cp`, `cut`,
`date`, `dirname`, `du`, `env`, `expand`, `expr`, `false`, `fold`, `head`, `id`, `join`,
`kill`, `link`, `ln`, `logname`, `mkdir`, `mkfifo`, `mv`, `nice`, `nohup`, `paste`,
`pathchk`, `pwd`, `readlink`, `realpath`, `rm`, `rmdir`, `sleep`, `split`, `sync`,
`tee`, `test`, `timeout`, `touch`, `tr`, `true`, `tsort`, `tty`, `uname`, `unexpand`,
`uniq`, `unlink`, `wc`.

### Implemented with known gaps

| Utility | Known gaps / notes |
| --- | --- |
| `csplit` | Line numbers, `/BRE/` and `%BRE%` with offsets, `{n}`/`{*}`, `-k -s -f -n`. `%BRE%` follows observed GNU behaviour (text before the split point is discarded). Not fuzzed. |
| `dd` | `if of bs ibs obs cbs count skip seek conv=` with `lcase ucase swab notrunc noerror sync excl nocreat block unblock`. `conv=ascii`, `ascii`, `ebcdic`, `ibm` report "not implemented". Statistics text is close to GNU but not byte-identical. |
| `df` | Basic `-P`/`-k` listing from `statvfs`; `-t`/`-i` handling minimal. |
| `echo` | Only `-n`; backslash escapes are not interpreted (POSIX allows the XSI escape behaviour; this follows the non-XSI form). |
| `ls` | POSIX options `-a -A -1 -l -C -x -m -d -R -r -t -S -s -i -F -p -n -g -o -q -f -k -H -L -u -c` accepted. Column layout uses byte lengths, not locale display widths. Long-format device numbers use `major()/minor()`. Default column output only on a terminal. |
| `nl` | `-l` handling is approximate. |
| `od` | Common `-A`, `-t` types, `-j`, `-N`, `-v`, `-w` implemented; spacing/width details are approximate relative to GNU and not guaranteed against the POSIX example output. |
| `pr` | `+page`, `-h -l -t -w -o -n -s -a -d -f/-F -m -column`; `-e`/`-i` are accepted and ignored; multi-column layout is basic. |
| `printf` | Core `%`-conversions and escapes implemented; character constants, `%b` quoting details and user length modifiers are incomplete. |
| `sort` | `-b -c -C -d -f -i -k -m -n -o -r -t -u` with `strcoll` collation. `-m` is a full in-memory sort (merged output is still ordered, no streaming merge). |
| `stty` | Terminal settings on standard input via `termios`: common `iflag/oflag/cflag/lflag`, `cs5..cs8`, baud rates, `min/time`, `rows/cols`, control characters, `-a`, `-g` (query output is this implementation's own token format, but it round-trips through `stty -g` and `stty "$(stty -g)"`). Not every platform-specific flag exists. |
| `tail` | `-n`, `-c`, `+` and `all-but-last` forms, `-f`; follow mode polls and may loop forever on pipes. |
| `who` | `utmpx`-based, `-m -T -u -q -H`; idle time is derived from `/dev/<line>` access time; alternate utmp file uses `utmpxname()` only on systems that provide it. |

### Not implemented

- Man pages and the per-utility requirement matrices described in `PLAN.md` are not
  written yet.
- GNU extensions (`--help`, `--version`, long options, `--color`, etc.).
- POSIX utilities that are not part of GNU coreutils (awk, sed, grep, find, ...).

## Layout

```
PLAN.md          design and conformance plan
CONFORMANCE.md   verification status and honesty notes
PORTABILITY.md   portability rules and platform-specific code
configure        POSIX sh feature probe -> config.mk
build.sh         POSIX sh build (compile lib/*.c -> libcu.a, src/*.c -> build/bin/*)
Makefile         thin POSIX make wrapper
include/cu.h     shared library interface
lib/             shared code: errors, xalloc, I/O, numbers, modes, signals, users, time
src/<name>.c     one executable per utility
tests/run.sh     POSIX sh smoke/regression suite
```
