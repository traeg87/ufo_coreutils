# Conformance and verification status

This project targets POSIX.1-2024 (IEEE Std 1003.1-2024, Issue 8) Shell and
Utilities, but it is **not certified** and the full requirement audit described in
`PLAN.md` has not been completed.

## What was checked

- All 67 executables build with `-std=c17 -Wall -Wextra -Wpedantic -Werror` under
  `_POSIX_C_SOURCE=202405L _XOPEN_SOURCE=800` on Fedora Linux (gcc 16.2.1, glibc).
  The same build is run in CI on Linux gcc/clang, 32-bit, musl, ASan/UBSan, macOS,
  and FreeBSD (see `.github/workflows/ci.yml`). All seven CI jobs pass.
- `tests/run.sh` passes 138/138 assertions. Coverage includes:
  - basics: `true`, `false`, `echo`, `printf`, `pwd`, `basename`, `dirname`,
    `uname`, `id`, `env`, `timeout`;
  - text I/O and text tools: `cat`, `tee`, `wc`, `head`, `tail`, `tsort`, `cmp`,
    `cksum`, `comm`, `cut`, `paste`, `uniq`, `fold`, `expand`, `unexpand`, `tr`,
    `split`, `nl`, `od`, `expr`, `test`/`[`, `join`, `sort`, `pr`, `csplit`, `dd`;
  - files: `cp`, `mv`, `ln`, `link`, `rm`, `unlink`, `mkdir`, `rmdir`, `chmod`,
    `touch`, `mkfifo`, `pathchk`, `readlink`, `realpath`;
  - disk/time/terminal/session: `date`, `df`, `du`, `ls`, `who`;
  - gap-closure checks for `echo` escapes, `printf` `%b`/character constants,
    `nl -l`, `od -a`/`-w`/offset, `pr -e`/`-i`/`-n`, `csplit` escaped delimiters and
    repeats, `sort -m`, `dd` EBCDIC/block conversions, `df -P`/`-t`, `tail -f` on
    pipes, `ls` column layout, `ln -L`/`-P`, and `touch -d`.
- The same suite passes under AddressSanitizer/UBSan with
  `ASAN_OPTIONS=detect_leaks=1` on Fedora Linux.
- Ad-hoc host-tool comparisons (GNU) during development covered `cksum`,
  `od` (default, `-c`, `-a`, `-tu1 -td1 -to1 -tx2 -tx4 -td4`, `-v`, `-w8`, `-j`, XSI `+offset`),
  `ls -1/-a/-l`, `du -s`, `csplit` (line numbers, `/re/` offsets, `%re%`, repeats),
  `nl` (`-ba/-bt -l`), `df` formats, `sort -m`, `dd` conversions, `pr`, `who`,
  and `touch -d`.
- `stty -a` and `stty -g` (save/restore) were checked on a pseudo-terminal with a
  Python `pty` helper.

## What is not verified

- `docs/conformance/<utility>.md` contains requirement-group checklists for all 67
  utilities, but these are not a line-by-line SHALL traceability matrix, and every
  normative sentence has not been mapped to a test.
- Options and edge cases not exercised by `tests/run.sh` have not been verified,
  including: permission failures, SIGPIPE behaviour, NUL-containing input for every
  text tool, invalid multibyte input, timezone and locale variation, large files,
  symlink cycles, and root-only behaviour. Most utilities are covered by build check
  only where the checklist says so.
- No platform other than Linux glibc/gcc has been verified locally. The CI matrix
  has passed on all seven platforms, but only build plus the smoke/regression suite
  is exercised there.
- Differential comparison was ad hoc, not automated, and diagnostic wording is not
  claimed to match GNU or any other implementation (POSIX leaves wording
  unspecified).
- Per-utility manual pages are not written.

## Intentional choices

See `docs/DECISIONS.md` for the full list. Summary:

- Options are POSIX-style: option parsing stops at the first non-option operand
  (`getopt`), as permitted for utilities whose synopsis lists options first.
- Output diagnostics are our own wording, prefixed with the invoked command name.
- GNU-only extensions are not implemented.
- `du` defaults to 512-byte blocks as POSIX requires; `-k` uses 1024-byte blocks.
- `ls -l` prints a `total` line (in 512-byte units, or 1024 with `-k`) before
  directory contents.
- `csplit %BRE%` discards text before the split point, matching observed GNU
  behaviour.
- `echo` interprets XSI escape sequences.
- `stty -g` uses its own round-trippable token format.
- `chgrp`/`chown -R` default to `-P` when no `-H`/`-L`/`-P` is given.
