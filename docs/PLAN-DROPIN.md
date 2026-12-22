# Plan: make `ufo-coreutils` a drop-in replacement

This plan has two profiles because GNU and BSD behavior conflict in some places.

- **POSIX profile:** default. Builds only POSIX utilities and POSIX options.
- **GNU profile:** optional. Target GNU coreutils 9.x on Linux.
- **BSD profile:** optional. Target FreeBSD base and shared BSD tools.
- Select the profile with `./configure --profile=posix`, `--profile=gnu`, or
  `--profile=bsd`.

After this plan is complete, execute `docs/PLAN-32BIT.md` for the 32-bit build.

## Method for extensions, profile behavior, commands, and extras

Use both rooms for every GNU/BSD extension, profile behavior, new command, and
BSD extra:

- **White room:** get behavior only from public manuals, POSIX, RFCs, standards,
  and command help text. Do not read GNU, BSD, macOS, or other reference source
  code or test suites. Write the code and specification in our own words. Put a
  spec sheet in `docs/extra/`.
- **Black room:** compare only stdout bytes, exit status, and file effects
  against reference binaries. Pin the reference version and platform. Do not copy
  reference code. Record every difference and classification in
  `docs/extra/DIFFERENTIAL.md`.
- **Required artifacts:** every new command or extension gets a spec sheet in
  `docs/extra/`, a checklist in `docs/conformance/`, a manual page in `man/`, own
  tests in `tests/dropin.sh` or `tests/extra.sh`, and black-room cases in
  `tests/extra-diff.sh`. Profile behavior must live behind the profile setting
  and must be tested in both profiles.

"Drop-in" has four levels:

1. Same program names and basic options.
2. Same output, file effects, and exit status for common use.
3. Same edge behavior, locale behavior, and diagnostics that scripts depend on.
4. Same package layout, manual pages, and aliases.

## Phase 0: Measure the gap

- Keep a manifest of all GNU coreutils names, FreeBSD base names, and BSD extras.
- Record for each program: present or missing, options, output, status, and file effects.
- Record conflicts that need separate profile behavior: `stat -f`, `head -n -1`,
  `timeout` status, `echo` escapes, `od` layout, and `ls -l`.
- Turn each gap into a tracked test case.

Status: started. `tests/manifest.sh` builds the list. `docs/DROPIN-MANIFEST.md`
records the baseline. `configure` accepts `--profile=gnu|bsd|posix`.

## Phase 1: GNU command-line interface

- Share one long-option parser helper. Do not need GNU libraries.
- Add `--help`, `--version`, long options, and GNU option-order behavior.
- Add missing GNU tools: `arch`, `b2sum`, `base32`, `base64`, `basenc`, `chcon`,
  `dir`, `dircolors`, `factor`, `hostid`, `numfmt`, `pinky`, `ptx`, `runcon`,
  `shred`, `shuf`, `tac`, and `vdir`.
- Add common GNU extensions: `date -d`, `sort -V`, `uniq -i` and `-D`, `split -n`,
  `cp --parents`, and `ls --color`.
- Keep POSIX behavior unless `POSIXLY_CORRECT` or the profile requires a change.

Status: long-option coverage complete. `lib/longopts.c` adds shared long-option
parsing, unique-prefix matching, `--help`, `--version`, and GNU option permutation
after operands for the existing commands. The long-option table covers all 905
options seen in host GNU 9.10 help text, with 0 missing.

Completed commands in these passes: `arch`, `dir`, `vdir`, `tac`, `base64`,
`base32`, `hostid`, `factor`, `shuf`, `b2sum`, `shred`, `pinky`, `basenc`, `chcon`,
`runcon`, `numfmt`, `dircolors`, and `ptx`. All planned missing GNU names are now
present. The shared option parser now permutes options after operands. The planned
common extensions `date -d`, `sort -V`, `uniq -i` and `-D`, `split -n`, `cp
--parents`, and `ls --color` are implemented. Later passes added GNU short and
long options for `cat` (`-n`, `-b`, `-s`, `-E`, `-T`, `-A`, `-v`), `head` (`-q`,
`-v`), `uname` (`-p`, `-i`, `-o`), `date` (`--iso-8601`, `--rfc-3339`,
`--rfc-email`), and long aliases for existing options. Later passes added GNU
options for `basename` (`-a`, `-s`, `-z`), `dirname` (`-z`), `env` (`-i`, `-0`,
`-u`, `-C`, `-S` and their long names), and `md5sum`/`sha*sum` (`--zero`,
`--ignore-missing`, `--strict`, `-w`, `--tag`, and the full long-option table).
Later passes added GNU options for `comm`/`cut`/`head`/`paste`/`uniq`
(`--zero-terminated`), `cut` (`--complement`, `--output-delimiter`), `expand`
(`--initial`), `tr` (`--truncate-set1`), `id` (`--context`, `--zero`), `sync`
(`--data`, `--file-system`), `rm`/`rmdir` (`--dir`, `--verbose`), `touch`
(`--no-dereference`), `env` (`--argv0`), `stty` (`--all`, `--save`, `--file`),
`cmp` (`--bytes`, `--ignore-initial`, `--print-bytes`), `wc` (`--max-line-length`,
`--files0-from`, `--total`), `readlink`/`realpath` canonicalization and zero
options, and `hostname` (`--alias`, `--all-fqdns`, `--boot`, `--nis`). Later
passes added GNU options for `chmod`/`chown`/`chgrp` (`--changes`, `--quiet`,
`--verbose`, `--reference`, `-h`), `ln`/`mv`/`install` (backup, suffix,
no-dereference, relative, target-directory, update, verbose, no-clobber),
`tee` (`-p`, `--output-error`), `timeout` (`--verbose`), `env` (`--debug`),
`mkdir` (`--verbose`), `join` (`-i`, `-z`), `csplit` (`-b`, `-z`), `split`
(`-e`, `-u`), and `date` (`-f`, `-r`). Later passes added GNU options for `cp`
(`-a`, `-b`, `-d`, `-l`, `-n`, `-s`, `-S`, `-t`, `-T`, `-u`, `-v`, `-x`,
`--reflink`, `--sparse`), `sort` (`-g`, `-h`, `-M`, `-R`, `-s`, `-z`,
`--files0-from`, `--buffer-size`, `--debug`, `--temporary-directory`), `tail`
(`--pid`, `--quiet`, `--retry`, `--silent`, `--sleep-interval`, `--verbose`,
`-z`), `split` (`-C`, `-t`), `stat --cached`, and `date --resolution` and
`--set`. Later passes added `cksum` options (`-a`, `-c`, `-l`, `-w`, `-z`) with
CRC, crc32b, MD5, SHA-1, and SHA-2 algorithms, and the remaining `ls`, `dir`,
and `vdir` options (`--context`, `--dereference`, `--dired`, `--escape`,
`--human-readable`, `--ignore`, `--ignore-backups`, `--indicator-style`,
`--kibibytes`, `--literal`, `--quote-name`, `--sort`, `--tabsize`, `--time`,
`--time-style`, and `--width`). Later passes added `du` options (`--apparent-size`,
`--block-size`, `--bytes`, `--count-links`, `--exclude`, `--exclude-from`,
`--files0-from`, `--human-readable`, `--max-depth`, `--no-dereference`, `--null`,
`--separate-dirs`, `--threshold`, `--time`, `--time-style`, `--total`), `df`
options (`--all`, `--block-size`, `--exclude-type`, `--human-readable`,
`--inodes`, `--local`, `--print-type`, `--si`, `--type`), `od --strings`, the
`kill` long options (`--all`, `--list`, `--pid`, `--queue`, `--require-handler`,
`--show-process-state`, `--signal`, `--table`, `--timeout`, `--verbose`), and all
`pr` long options (`--across` through `--width`, with `--pages`, `--sep-string`,
`--date-format`, `--first-line-number`, `--omit-pagination`, `--page-width`,
`--separator`, `--show-control-chars`, and `--show-nonprinting`). The shared
table now covers 905 long options and has 0 missing against host GNU help text.
Full `ptx` formatting options are implemented: word-boundary wrapping, custom truncation flags, references, roff and TeX formats, and traditional `-G` mode. One `-A` multi-word head edge at large widths is recorded in `docs/extra/DIFFERENTIAL.md`.

## Phase 2: Output and status parity

- Compare output bytes, status, and file effects against GNU for every option group.
- Match important environment variables: `POSIXLY_CORRECT`, `BLOCK_SIZE`,
  `QUOTING_STYLE`, `SORT_*`, `TZ`, and locale settings.
- Match status codes and file names that scripts depend on.
- Fix known gaps: `fmt` tab indentation and `-t` cases, `ls -l` layout, `dd`
  statistics, and `od` formats.
- Add a regression test for every fixed gap.

Status: complete. `fmt` now counts tab stops for widths and handles tagged
paragraphs. `ls -l` adds the SELinux/ACL mode indicator. `od` handles multiple
types with aligned columns, `-t f8` normal values, and the `z` printable suffix.
`dd` now prints timing and rate statistics after the byte count. Regression cases
were added to `tests/dropin.sh` and `tests/extra-diff.sh`. `ls`, `du`, and `df`
now read block-size environment variables (`LS_BLOCK_SIZE`, `DU_BLOCK_SIZE`,
`DF_BLOCK_SIZE`, `BLOCK_SIZE`, `BLOCKSIZE`) and `POSIXLY_CORRECT`. GNU defaults
are 1024-byte blocks and BSD defaults are 512-byte blocks. `date` and `touch`
now accept time_t -1 (1969-12-31 23:59:59 UTC) as a valid time instead of
reporting an error. Checked host GNU `sort`: it uses `TMPDIR` and the locale, not
`SORT_*` variables. `ls` now implements `QUOTING_STYLE` values `literal`, `shell`,
`shell-always`, `shell-escape`, `shell-escape-always`, `c`, `escape`, `locale`,
and `clocale`. Locale collation for `ls` and `sort` was checked against host GNU
in the C and `en_US.UTF-8` locales. `ptx` now matches host GNU for `-r`, `-R`,
`-O`, `-T`, `-M`, `-i`, and `-o` at normal widths, with new differential cases.
`od` now matches host GNU for `-t a` high bytes, `-t f4` and `-t f8` shortest
round-trip values, and multi-type column spacing, including partial blocks. `dd`
now supports `iflag=skip_bytes`, `count_bytes`, `fullblock`, `oflag=append`,
`seek_bytes`, `status=none`, and `status=noxfer`. `ptx` now keeps original
punctuation, repeated spaces, and line endings in contexts; splits sentences at
line-ending punctuation; handles `-S` sentence regular expressions, `-W` word
regular expressions, and `-b` break files; and escapes roff quotes and TeX
special characters. `-F` accepts C-style escapes. Diagnostic wording is our own,
as allowed by POSIX and recorded in `docs/DECISIONS.md`. Narrow-width `ptx`
wrapping now matches GNU in differential cases, and traditional `-G` mode is implemented. One `-A` multi-word head edge at large widths is recorded in `docs/extra/DIFFERENTIAL.md`. All other Phase 2 items are covered by tests.

## Phase 3: BSD profile

- Add FreeBSD base behavior behind the BSD profile.
- Add BSD-only tools: `col`, `colcrt`, `colrm`, `column`, `hexdump`, `look`, `rev`,
  `ul`, and `wall`.
- Add BSD option meanings where they do not collide with GNU options.
- Run the differential checks on FreeBSD, NetBSD, OpenBSD, and macOS.
- Keep shared code in one path and keep profile differences small and named.

Status: local work done. All nine BSD-only tools are built in both profiles and
have manual pages, checklists, spec sheets, and host comparisons. `col` handles
overstrike, carriage return, tabs, and space-to-tab output; `colcrt` handles
underlining and `-2`; `column` handles empty-line and list-column layout;
`hexdump` supports custom `-e`/`-f` formats for common conversions; `look`
accepts `-t`; and `col`, `column`, `hexdump`, and `colcrt` have new
differential cases. The BSD profile gives `stat` the FreeBSD default output,
`-t` timestamp formatting, `-x` verbose output, and BSD fields `%r`, `%k`,
`%SB`, and `%#Xf`. It removes the Linux SELinux `.` mode marker from `ls -l`.
`tests/profile.sh` checks both profiles. Differential runs on FreeBSD, NetBSD,
OpenBSD, and macOS hosts are still blocked because those hosts are not available
locally. Full shared-tool FreeBSD behavior differences also remain to do.

## Phase 4: Speed and reliability

- Set a target to match GNU within about 2x for common large-file paths.
- Improve `sort`, `split`, and text tools where gaps remain.
- Run sanitizer, leak, bad-input, signal, permission, and long-line tests.
- Test large files, pipes, broken output, and interrupted I/O.

Status: complete for local checks. An AddressSanitizer/UBSan/leak run found
and fixed a stack overflow in `ls -l` when the SELinux/ACL mode marker was
appended to an 11-byte mode buffer. The sanitizer run now passes
`tests/run.sh`, `tests/edge.sh`, `tests/fuzz.sh`, and `tests/extra.sh`. The
`stdbuf` preload path now works when the build uses ASan: `build.sh` builds the
preload library without sanitizer flags, and `stdbuf` adds
`verify_asan_link_order=0` to `ASAN_OPTIONS` for ASan builds. This lets
sanitized utilities and host commands load the preload library.

A 32 MiB benchmark pass (`tests/bench.py 32`) is in `docs/PERFORMANCE.md`.
Plain `sort` now compares whole lines without per-compare allocations and uses
fast byte comparison in C and C.UTF-8 collation. The 200k-line sort time moved
from 415.90 ms to 255.97 ms (1.72x host), meeting the about 2x target for the
measured paths. `wc -c` now uses file size information for regular files, so a
sparse 5 GiB file counts in about 0.001 s instead of reading all bytes. The edge
suite now checks sparse 3 GiB and regular 8 MiB files, long lines, broken pipes,
`/dev/full` writes, permission errors, blocked FIFO reads with `timeout`, and
multiple pipe stages. A repeat 32 MiB benchmark kept every measured path below
the 2x target (`sort` 1.83x, `split` 1.34x).

## Phase 5: Package and release

- Install every program under the expected name.
- Install one manual page per program.
- Add package checks for missing commands, aliases, and pages.
- Publish two reports: GNU profile and BSD profile.
- Call the project "drop-in" only when the manifest is complete and all profile
  tests pass.

Status: package and release artifacts complete for local checks.
`tests/package.sh` installs into a temporary root and passes 355 checks for all
117 programs, the `[` alias behavior, `libstdbuf.so`, all 117 manual pages, and
no stale extra commands or pages. `docs/REPORT-GNU.md` and `docs/REPORT-BSD.md`
record current coverage, checks, and gaps. The long-option manifest is complete
(905 known, 0 missing), and both profiles pass their profile and option tests.
Full public drop-in status is still bounded by the accepted differences listed
in `docs/extra/DIFFERENTIAL.md` and by external FreeBSD, NetBSD, OpenBSD, and
macOS host runs that were not available locally.
