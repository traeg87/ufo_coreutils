# Conformance and verification status

This project targets POSIX.1-2024 (IEEE Std 1003.1-2024, Issue 8) Shell and
Utilities, but it is **not certified**. The Phase 5 artifacts are in place:
manual pages, traceability gate, edge/fuzz harnesses, automated differential
runs with a triage list, and a performance pass. The checklists are
requirement-group traceability, not a sentence-by-sentence SHALL extraction.

## What was checked

- All 117 executables build with `-std=c17 -Wall -Wextra -Wpedantic -Werror` under
  `_POSIX_C_SOURCE=202405L _XOPEN_SOURCE=800` on Fedora Linux (gcc 16.2.1, glibc).
  The same build is run in CI on Linux gcc/clang, 32-bit, arm64, musl,
  ASan/UBSan, macOS, FreeBSD, NetBSD, OpenBSD and big-endian s390x via qemu-user
  (see `.github/workflows/ci.yml`). All eleven CI jobs pass at the 1.0 release.
- `tests/run.sh` passes 440/440 assertions. Every one of the 66 POSIX utilities
  plus `[` has direct tests (the pty checks for `tty`, `stty` and `nohup` run when
  `python3` is available; most `stty` coverage is there). Extra and BSD-profile
  utilities have additional suites: `tests/extra.sh` (105), `tests/dropin.sh`
  (348 GNU, 346 BSD), `tests/profile.sh` (4 GNU, 13 BSD), and
  `tests/extra-diff.sh` (276 passed, 5 skipped).
- The tests cover:
  - basics: `true`, `false`, `echo`, `printf`, `pwd`, `basename`, `dirname`,
    `uname`, `id`, `env`, `timeout`;
  - text I/O and text tools: `cat`, `tee`, `wc`, `head`, `tail`, `tsort`, `cmp`,
    `cksum`, `comm`, `cut`, `paste`, `uniq`, `fold`, `expand`, `unexpand`, `tr`,
    `split`, `nl`, `od`, `expr`, `test`/`[`, `join`, `sort`, `pr`, `csplit`, `dd`;
  - files: `cp`, `mv`, `ln`, `link`, `rm`, `unlink`, `mkdir`, `rmdir`, `chmod`,
    `chgrp`, `chown`, `touch`, `mkfifo`, `pathchk`, `readlink`, `realpath`;
  - disk/time/terminal/session: `date`, `df`, `du`, `ls`, `who`, `kill`, `sleep`,
    `sync`, `tty`, `nice`, `nohup`, `logname`;
  - options: `ls` (`-R -t -i -s -n -q -u -c -k -x -r -S -C -m -F -p` and `-l` total
    rules), `head` negative count, `tail -c +`, `tail -r`, `cut -b/-s`, `paste -s`,
    `comm -23`, `fold -s` (host-compared), `expand` stop lists, `tr -c`, `uniq -f/-s`,
    `join -t`, `sort -C/-f`, `printf` flags/escapes, `expr` operators, `test`
    operators, `id` flags, `uname` flags, `env -i`, `touch -c/-r`, `cp -p`,
    `mv` overwrite, `mkdir -p`, `rm -f/-r`, `readlink -n`, `realpath -e`, `df -k`,
    `du -a`, `dd obs=/notrunc/bs=count=`, `timeout` `-s/-p`, and `who` options;
  - error paths: missing input files for file-reading utilities, missing operands
    and usage errors, invalid names/signals/numbers, and write errors on `/dev/full`
    for 34 output-producing utilities;
  - permissions: unreadable files, unreadable and read-only directories (skipped
    when the test runs as root, because root bypasses mode bits);
  - signals and pipes: `kill -0/-s TERM`, `kill -l`; `cat` exits nonzero when `head`
    closes the pipe (SIGPIPE death, or a write error when SIGPIPE is inherited as
    ignored); `timeout` propagates the child's signal (checked with Python
    `returncode == -15`) and uses POSIX exit status 124 on timeout;
  - binary data: NUL bytes through `wc`, `od`, `cp`, `dd`, `split`, `head`, `tail`;
  - locales and time zones: `C` and a UTF-8 locale when available (`wc -m`, UTF-8
    filenames), invalid-byte filenames, `TZ=UTC0`/`EST5` offsets, `date -u`;
  - structures: symlink cycles under `chgrp -R -L`, `chown -R -L`, `cp -R`, `du`,
    `rm -rf`; dangling symlinks with `-h` versus default mode;
  - larger files: 2 MiB buffered reads and writes in the suite, plus a separate
    3 GiB sparse-file check with `wc -c`, `head -c`, `tail -c`.
- The same suite passes under AddressSanitizer/UBSan with
  `ASAN_OPTIONS=detect_leaks=1` on Fedora Linux and on Alpine/musl in CI. Two
  sanitizer findings were fixed during this verification: a UBSan
  `qsort(NULL, 0, ...)` call in `ls`, and unchecked write errors. All stdout checks
  now test both `fflush()` and `ferror()`, because musl reports write failures via
  the error flag.
- Ad-hoc host-tool comparisons (GNU) during development covered `cksum`,
  `od` (default, `-c`, `-a`, `-tu1 -td1 -to1 -tx2 -tx4 -td4`, `-v`, `-w8`, `-j`,
  XSI `+offset`), `ls -1/-a/-l`, `du -s`, `csplit` (line numbers, `/re/` offsets,
  `%re%`, repeats), `nl` (`-ba/-bt -l`), `df` formats, `sort -m`, `dd` conversions,
  `pr`, `who`, `fold -s`, and `touch -d`.
- `tty`, `stty -a`, `stty -g` save/restore, separate `stty` operands, and `nohup`
  with a terminal were checked on a pseudo-terminal via a Python pty helper.
- `tests/edge.sh` passes 90/90: empty and no-newline inputs, `--` and dash names,
  invalid numbers, closed stdin/stdout, a 200 KB line, hard links, FIFOs including
  `tail -f`, deep directory trees, `RLIMIT_FSIZE` write failures, sparse and
  8 MiB streams, broken pipes, `/dev/full` writes, permission errors, blocked
  FIFO reads with `timeout`, and unset environment variables.
- `tests/fuzz.sh` passes 434/434: deterministic malformed arguments for mode
  strings, `dd` operands, `od` formats/counts, `date` formats, `test`/`expr`,
  `tr`, `sort -k`, `split`, `csplit`, `pr`, `nl`, `head`, `cut`, and `expand`.
  No crash, signal death, or hang was found.
- `tests/differential.sh` passes 129/129 locally against GNU coreutils 9.10.
  `docs/DIFFERENTIAL.md` lists the compared cases and every triaged difference.
  CI runs it on the platform's host tools where enabled.
- `tests/traceability.sh` passes: 117 utility checklists, 585 requirement-group
  rows, no build-only placeholders, and a manual page for each utility.
- `tests/package.sh` passes 355 checks for 117 installed programs, the `[`
  alias, `libstdbuf.so`, 117 manual pages, and stale-file checks.
- `man/` has 117 roff manual pages generated from the checklists; all pages pass
  `groff -man` parsing. `make install` installs both binaries and manual pages.
- `docs/PERFORMANCE.md` records the streaming-path pass. `split -l` was changed
  from one write per line to a 64 KiB output buffer (about 22x slower than the
  host before, about 1.34x in the repeat 32 MiB test); zero counts are now
  rejected. All measured paths stay below the 2x target.
- `EXTENSIONS.md` documents the extensions policy and post-1.0 backlog.

## What is not verified

- `docs/conformance/<utility>.md` and `tests/traceability.sh` verify
  requirement-group traceability for all 117 utilities (585 rows). They are not a
  sentence-by-sentence SHALL traceability matrix, and every normative sentence is
  not individually mapped to a test.
- Every option combination and every POSIX edge condition is not exhaustively
  tested. Remaining gaps include: root-only behavior (setting the clock with
  `date`, changing ownership to another user, bypassing mode bits), signals other
  than SIGPIPE/SIGTERM in `timeout`, locales beyond C/C.UTF-8, filesystems other
  than the local test filesystem, very large regular (non-sparse) files, and
  permission cases that depend on special ACL or mount options.
- The pty checks are skipped when `python3` is not installed; the fuzz harness is
  deterministic and not coverage-guided.
- Local verification covers Linux glibc/gcc, Linux glibc/clang, ASan/UBSan with
  leak detection, musl (Alpine 3.20 container), and 32-bit Linux (Ubuntu 24.04
  container with `-m32`). macOS, the BSDs, and the CI runners for them were not
  run locally in this review; CI builds and runs the harnesses on the other
  platforms listed above. OpenBSD uses the direct `utmp.h` fallback in `who`
  (no record-type data there).
- `who` was compared against `/var/run/utmp` and a copy of it for the default
  output and all record/format options. Fedora's GNU `who` links with
  `libsystemd` and adds systemd login sessions, so its default output differs
  from the utmp file itself; our output matched the records read by
  `getutxent`.
- `cp -R` was checked on a synthetic root mounted as `/` in a bubblewrap mount
  namespace (directories, hard links, FIFO, absolute/relative/dangling/cyclic
  symlinks, odd names, 1200-level deep tree, writable and unreadable entries),
  with the destination outside the walked tree for the clean-copy case. The
  real host root was not copied. A destination inside the source tree is now
  diagnosed before any copy starts.
- `printf` large float precisions (`%.2147483647f`, `e`, `g`, and `%#g`,
  including widths near `INT_MAX`) were streamed under `ulimit -v 262144` without
  large allocation; small precisions matched GNU output, including `inf`/`nan`.
- Differential comparison covers the listed cases, not every utility/option pair.
  Diagnostic wording is not claimed to match GNU or any other implementation
  (POSIX leaves wording unspecified).

## Intentional choices

See `docs/DECISIONS.md` for the full list. Summary:

- Options are POSIX-style: option parsing stops at the first non-option operand
  (`getopt`), as permitted for utilities whose synopsis lists options first.
- Output diagnostics are our own wording, prefixed with the invoked command name.
- GNU-only extensions and long options are implemented where documented in
  `docs/PLAN-DROPIN.md`, `EXTENSIONS.md`, and `docs/extra/DIFFERENTIAL.md`;
  accepted limits remain listed there.
- `du` defaults to 512-byte blocks as POSIX requires; `-k` uses 1024-byte blocks.
- `ls -l` prints a `total` line (in 512-byte units, or 1024 with `-k`) before
  directory contents.
- `csplit %BRE%` discards text before the split point, matching observed GNU
  behaviour.
- `echo` interprets XSI escape sequences.
- `stty -g` uses its own round-trippable token format.
- `chgrp`/`chown -R` default to `-P` when no `-H`/`-L`/`-P` is given.
