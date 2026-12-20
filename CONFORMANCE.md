# Conformance and verification status

This project targets POSIX.1-2024 (IEEE Std 1003.1-2024, Issue 8) Shell and
Utilities, but it is **not certified** and the full requirement audit described in
`PLAN.md` has not been completed.

## What was checked

- All 67 executables build with `-std=c17 -Wall -Wextra -Wpedantic -Werror` under
  `_POSIX_C_SOURCE=202405L _XOPEN_SOURCE=800` on Fedora Linux (gcc 16.2.1, glibc).
- `tests/run.sh` passes 106/106 assertions. It covers:
  - basics: `true`, `false`, `echo`, `printf`, `pwd`, `basename`, `dirname`,
    `uname`, `id`, `env`, `timeout`;
  - text I/O and text tools: `cat`, `tee`, `wc`, `head`, `tail`, `tsort`, `cmp`,
    `cksum`, `comm`, `cut`, `paste`, `uniq`, `fold`, `expand`, `unexpand`, `tr`,
    `split`, `nl`, `od`, `expr`, `test`/`[`, `join`, `sort`, `pr`, `csplit`, `dd`;
  - files: `cp`, `mv`, `ln`, `link`, `rm`, `unlink`, `mkdir`, `rmdir`, `chmod`,
    `touch`, `mkfifo`, `pathchk`, `readlink`, `realpath`;
  - disk/time/terminal/session: `date`, `df`, `du`, `ls`, `who`.
- Ad-hoc manual checks compared outputs against host GNU tools for `cksum`,
  `od -An -tx1`, `ls -1`, `ls -a`, `du -s` (with `POSIXLY_CORRECT=1`), `csplit`
  (line numbers, `/re/` offsets, `%re%`), `who`, and `pr -t -n`.
- `stty -a` and `stty -g` (save/restore) were checked on a pseudo-terminal.

## What is not verified

- Full SHALL-by-SHALL traceability matrices for each utility (planned in `PLAN.md`)
  do not exist yet.
- Options and edge cases not exercised by `tests/run.sh` have not been verified,
  including: permission failures, SIGPIPE behaviour, NUL-containing input for every
  text tool, invalid multibyte input, timezone and locale variation, large files,
  symlink cycles, and root-only behaviour.
- No platform other than Linux glibc/gcc has been built or tested.
- The following utilities have documented gaps (see `README.md`): `csplit`, `dd`,
  `df`, `echo`, `ls`, `nl`, `od`, `pr`, `printf`, `sort`, `stty`, `tail`, `who`.
- Differential comparison was ad hoc, not automated, and diagnostic wording is not
  claimed to match GNU or any other implementation (POSIX leaves wording
  unspecified).

## Intentional choices

- Options are POSIX-style: option parsing stops at the first non-option operand
  (`getopt`), as permitted for utilities whose synopsis lists options first.
- Output diagnostics are our own wording, prefixed with the invoked command name.
- GNU-only extensions are not implemented.
- `du` defaults to 512-byte blocks as POSIX requires; `-k` uses 1024-byte blocks.
- `ls -l` prints a `total` line (in 512-byte units, or 1024 with `-k`) before
  directory contents.
- `csplit %BRE%` discards text before the split point, matching observed GNU
  behaviour.
