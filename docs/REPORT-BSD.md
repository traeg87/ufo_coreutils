# BSD profile report

This report covers the BSD profile (`./configure --profile=bsd`).

## Program coverage

- 117 built programs: the 108 GNU coreutils names, `[` alias, and the 9 BSD
  extras (`col`, `colcrt`, `colrm`, `column`, `hexdump`, `look`, `rev`, `ul`,
  `wall`).
- 117 manual pages and checklists are present.

## Profile behavior checked on Linux

- `tests/profile.sh`: 13 passed in the BSD build. It checks:
  - `--version` reports the bsd profile.
  - `stat -f FORMAT` uses BSD format meanings such as `%z`, `%N`, `%#Xf`, and
    `%k`.
  - `stat` default output uses the FreeBSD field order and quoted times.
  - `stat -t FORMAT` controls timestamp text.
  - `stat -x` prints the verbose form.
  - `stat -n` suppresses the final newline.
  - `stat -l` and `stat -s` produce output.
  - `ls -l` omits the Linux SELinux `.` marker.
- `tests/dropin.sh`: 346 passed in the BSD build. Option parsing stops at the
  first operand, matching POSIX/BSD behavior.
- `tests/package.sh`: 355 checks passed in the local package run for all 117
  programs, the `[` alias, `libstdbuf.so`, 117 manual pages, and stale-file
  checks.
- Block-size environment variables and `POSIXLY_CORRECT` are covered in both
  profiles.

## Limits and remaining work

- Full FreeBSD base behavior differences beyond `stat`, `ls`, and option order
  are not complete.
- BSD `stat` default output and `-t` time formatting are implemented. File flags
  read as 0 on Linux, and `%SB` birth time is a placeholder because Linux does
  not expose it here.
- BSD-only tools now cover more host cases: `col` overstrike, carriage return,
  tabs and space-to-tab conversion; `colcrt` underlining and `-2` half lines;
  `column` empty-line and list-column behavior; `look -t`; and `hexdump -e`/`-f`
  custom formats for common byte, word, character, named-character, printable,
  and address units.
- Differential runs on FreeBSD, NetBSD, OpenBSD, and macOS hosts have not been
  performed in this local run.
- GNU long options remain available in the shared parser and are not disabled
  by the BSD profile.

Level reached: program names, package layout, BSD profile switches, and local
profile tests are in place. Full BSD drop-in status still waits on external
FreeBSD, NetBSD, OpenBSD, and macOS host runs and remaining shared-tool BSD
behavior differences.
