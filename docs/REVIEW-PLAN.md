# Review plan: every command, bugs, memory, limits, unusual behavior

This plan covers a full review of all 66 POSIX.1-2024 utilities plus `[` (67
executables) after the limits sweep. It also closes the runtime checks that were
still marked "not verified" in `CONFORMANCE.md`.

The goal is to find and fix:

- memory bugs: leaks, use after free, unchecked allocation growth, overflow in
  size and offset arithmetic, missing error checks on flush/close;
- limits: fixed buffers for paths, lines, names, directory entries, argument or
  option counts, signal/uid/gid caches, and hard caps on counts, widths or
  precisions;
- unusual behavior: differences from POSIX.1-2024, surprising failure modes,
  wrong exit status, silent truncation, data loss, hangs, or unbounded resource
  use on odd but legal input;
- portability risks: non-POSIX API, platform assumptions in `src/` instead of
  `lib/portable/`, 32-bit and big-endian mistakes.

## Rules for the review

1. One command per pass. Read the whole source file, then list every finding
   with file, line, trigger, and expected behavior.
2. Use the POSIX.1-2024 page as the authority. Use host GNU tools only as a
   black-box reference to find suspicious areas, then triage each difference as
   bug, allowed choice, or unspecified behavior (`docs/DIFFERENTIAL.md`).
3. Do not only test normal input. For each utility try: empty input, no final
   newline, NUL bytes, very long lines, very long paths, deep trees, huge
   numeric arguments (`INT_MAX`, more than `LLONG_MAX`), repeated options,
   interleaved operands, `--`, `-` operand, closed stdin/stdout, `/dev/full`,
   `RLIMIT_FSIZE`, `ulimit -n`, SIGPIPE, unreadable and read-only files and
   directories, non-UTF-8 names, and C and UTF-8 locales.
4. A finding is closed only when a test reproduces it and the fix is checked.
   Add a regression case to `tests/` for each confirmed bug.
5. Never commit or push without an explicit request.

## Static checks (run over all sources first)

- Run `grep`/`code_search` for fixed buffers and caps: `PATH_MAX`, `NAME_MAX`,
  `BUFSIZ`, `char buf[N]`, `char name[`, `[256]`, `[512]`, `[1024]`, `[4096]`,
  fixed arrays of pointers, `MAX_`, magic numeric limits.
- Find string functions that can truncate or overflow: `sprintf`, `strcpy`,
  `strcat`, `strncpy`, unchecked `snprintf` return values, `asprintf` without
  error check.
- Find numeric parsing and arithmetic: `atoi`, `atol`, `strtol` without
  `errno`/end checks, signed overflow, `int` multiplication before `size_t`,
  `n * sizeof`, casts between `size_t`, `off_t`, `long long`, and `int`.
- Find resource handling: `opendir`/`closedir` on every path, recursive
  directory walking, open file descriptors across `fork`/`exec`, signal
  handlers that are not async-signal-safe, `EINTR` loops, partial read/write
  loops, final `fflush`/`ferror`/`close` checks.
- Find option and operand handling: `getopt` string matches the POSIX page,
  missing `--`, wrong exit status, diagnostics on stdout instead of stderr.
- Build with `WERROR=1`, GCC and Clang, ASan/UBSan with leak detection, and
  GCC `-fanalyzer` (or Clang static analyzer) on the library and utilities.
- Re-run the existing suites after each batch: `run.sh`, `edge.sh`, `fuzz.sh`,
  `differential.sh`, `traceability.sh`.

## Per-command checklist

Every command gets these checks:

- [ ] All options, operands, environment variables, and exit statuses match the
      2024 page; unknown options and missing operands fail cleanly.
- [ ] No fixed-size buffer for paths, lines, names, or entries; dynamic growth
      handles `SIZE_MAX / 2` safely and reports out-of-memory.
- [ ] All reads/writes handle short counts and `EINTR`; final flush, close, and
      unlink errors change the exit status.
- [ ] Numeric operands are range checked; no signed overflow or wrap-around.
- [ ] File metadata, symlinks, hard links, cycles, and permission errors are
      handled as the page requires.
- [ ] Signals follow the ASYNCHRONOUS EVENTS section; cleanup is safe.
- [ ] Locale use is limited to the categories the page names.
- [ ] No non-POSIX API without a guarded fallback; no platform branch outside
      `lib/portable/`.
- [ ] Output and side effects checked by hand on edge input, and compared with
      a host reference where useful.
- [ ] Manual page and `docs/conformance/<utility>.md` still match behavior.

## Order of work

Order is by risk and payoff. Finish one group, run all suites, then continue.

### Group A - largest and most stateful (do first)

| Utility | Focus areas |
| --- | --- |
| `ls` | columns, widths, `COLUMNS`, long format, device numbers, sort/collation, `-R` cycles, huge directories, filename bytes, `-q`, `-f`, `-L`/`-H` |
| `sort` | key parsing, field separators, collation, numeric overflow, huge lines, `-m` merge, `-o` same file, `-c`/`-C` exit status, temporary memory use |
| `cp` | recursive walk, destination inside source, `-L`/`-H`/`-P`, cycles, metadata, permissions, sparse/holes (no corruption), same file, special files, long paths, partial copy cleanup, close errors |
| `mv` | cross-device fallback, existing destination, directories, symlinks, hard links, partial failure, source removal after copy, long paths |
| `dd` | block sizes, `count`/`skip`/`seek` overflow, `conv=` combinations, signals and partial blocks, statistics on stderr, `iflag`/`oflag` absent by POSIX, closing checks |
| `stty` | termios mapping, `-g` round trip, save/restore, real pty vs no tty, partial operands, optional flags, integer overflow, rows/cols |
| `date` | format expansion, `%` edge cases, huge formats, timezone jumps, `-u`, date setting errors, locale, leap years, range limits |
| `pr` | page layout, form feeds, columns, tabs, long lines, header truncation, `-l 0`, width, `-m` |
| `od` | type specs, counts, offsets, `-j`/`-N` overflow, huge widths, floats, endianness, non-seekable input, legacy options |
| `expr` | grammar, index/substr/length with empty strings, numeric vs string comparison, overflow, invalid regex, nested expressions, exit codes 0/1/2/3 |
| `test` / `[` | operator parsing, missing arguments, `-a`/`-o` ambiguity, files, symlinks, `-nt`/`-ot`/`-ef`, integers, `=`/`==`, `--`, `]` rule |
| `csplit` | regex errors, offsets, repeats, `{*}`, line numbers, output file naming, removal on error, huge input, pattern at EOF |
| `tail` | `-f` on regular file, pipe, FIFO, deletion/rotation, `-r`, `-c`/`-n` with huge and `+`/`-`, partial last line, SIGINT/SIGTERM cleanup |
| `split` | suffix overflow, `-a`/`-b`/`-l` overflow, zero/negative values, `-` input, output errors, cleanup of partial files |
| `join` | field counts, separators, duplicate keys, unsorted warnings, huge lines, multi-byte locale, `-o` formats |
| `df` | mount table parsing, escapes, long device names, `-P`, `-t`, missing files, `statvfs` overflow, percent rounding |
| `du` | hard links counting, symlinks, cycles, deep trees, overflow of block sums, `-s`, multiple operands, unreadable directories |
| `who` | real `/var/run/utmp`, alternate file, field sizes without NUL, `-m`, `-q`, `-T`, `-u` idle, `-a` record types, bad files |

### Group B - file operations and metadata

| Utility | Focus areas |
| --- | --- |
| `chmod` | symbolic parser, `X`, `s`/`t`, `+`/`=` with umask, numeric modes with leading zeros/overflow, `-R` symlinks and cycles |
| `chown`, `chgrp` | `-h`, `-R` `-H`/`-L`/`-P`, numeric overflow, user/group lookup, symlink cycles, clearing ownership not POSIX |
| `ln` | hard vs symbolic, `-f`, `-n` not POSIX, directories, existing targets, same file, dangling links |
| `rm` | `-r` deep trees and cycles (no recursion limit), `-f`, write-protected files and stdin prompt, read-only dirs, unlink errors, `--` |
| `rmdir`, `mkdir` | `-p` partial failure, paths ending in `/`, `.`/`..`, mode and umask, symlink operands |
| `touch` | `-r`, `-t`, `-d`, timestamp parsing and range, `-a`/`-m`, missing files with `-c`, symlink handling, errors |
| `mkfifo`, `link`, `unlink` | existence, permissions, directories, symlinks, long paths, errors |
| `readlink`, `realpath` | relative paths, `-f`/`-e`/`-m`/`-E`, dangling links, loops, long paths, empty path, trailing slashes |
| `pathchk` | `-p` limits, `-P`, component length, empty names, trailing slash, non-portable bytes |
| `basename`, `dirname` | trailing slashes, `//`, all slashes, empty string, options, long paths |
| `ls` follow-up, `pwd` | `-L`/`-P` with deleted directory, symlinked cwd, `$PWD` validation, very long path |
| `chmod`/`chown` tree walker + `cp`/`mv` shared walker | one shared review of cycle detection, fd use, memory growth |

### Group C - text, parsing, and checksums

| Utility | Focus areas |
| --- | --- |
| `cat` | `-u`, `-` repeated, binary, write errors, closed stdout, huge files |
| `head` | `-n`/`-c`, negative counts, zero, huge counts, partial lines, multiple files, headers |
| `wc` | `-c -l -w -m -L`, huge files, multibyte/invalid sequences, NUL, multiple files, total line |
| `cut` | `-b`/`-c`/`-f`, open ranges, overlapping/repeated ranges, `-d`, `-s`, `-n`, huge lists, multibyte |
| `paste` | `-d` escapes, `-s`, missing trailing newlines, multiple files, `-` |
| `comm` | unsorted input, collation, multiple operands, huge lines, repeated suppression flags |
| `uniq` | `-c`, `-d`/`-u`, `-f`/`-s`, `-i`, field parsing, huge lines, multibyte, output count formatting |
| `fold` | `-b`, `-s`, width overflow, zero/negative, tabs, multibyte display width, incomplete lines |
| `expand`, `unexpand` | tab stops list, `-a`, repeated/increasing/overflow stops, tabs and backspaces, huge lines |
| `tr` | set syntax, ranges, repeats, escapes, `-c`, `-d`, `-s`, `-t`, multibyte bytes, complement edge cases |
| `nl` | section delimiters, `-l` blank grouping, numbering formats, widths, empty lines, `-s`, `-v`/`-i` overflow |
| `cmp` | `-l`, `-s`, offsets, EOF messages, special files, non-seekable input, errors |
| `cksum` | CRC correctness on binary/large files, `-a` absent (POSIX only), format and size field for huge files |
| `echo` | escapes, `-n`, option-like first argument, no-NUL, binary safety |
| `printf` | format repeats, `%b` escapes, width/precision overflow, huge float precision, integer overflow, char constants, write errors |
| `tsort` | cycles (diagnostic and output), duplicate edges, self loops, huge input, odd tokens, newline-separated tokens |
| `env` | `-i`, `-u`, `-C` not POSIX, name/value validation, empty value, exec errors, signal exit status, `--` |
| `timeout` | duration parsing/overflow, `-s`, `-k`, signal forwarding, exit 124/125/126/127, child cleanup |

### Group D - small process and identity utilities

| Utility | Focus areas |
| --- | --- |
| `id` | `-g -G -u -n -r`, missing user, numeric uid/gid overflow, group list growth, current user failure |
| `who`, `logname` | login name retrieval, no controlling terminal, errors |
| `tty` | stdin not a tty, closed stdin, `-s`, errors |
| `kill` | `-l`, `-s`, huge numbers, negative and 0 signals, signal names with/without SIG, no shell-killing tests inside scripts |
| `nice` | `-n` range, permission failure, exec errors, exit status propagation |
| `nohup` | stdout redirection when tty, `nohup.out` creation and append, failure to write, exit status |
| `sleep` | fractions, huge values, multiple operands, NaN/inf, invalid suffix |
| `uname` | each flag, combinations, missing support, output length |
| `true`, `false` | options handling per POSIX, exit status |
| `sync` | argument handling, errors |
| `tee` | `-a`, `-i` not POSIX, multiple files, partial write, errors on one output |
| `timeout` follow-up, `env`/`nice`/`nohup` | shared exec helper review |
| `date` follow-up | time formatting shared with `ls` and `who` |

### Group E - shared library review

Read all of `lib/` and `include/cu.h` last, with the findings from groups A-D:

- allocation wrappers and overflow checks;
- dynamic buffer growth doubling overflow;
- `getopt` wrapper and `opterr`/diagnostic conventions;
- I/O loops, `EINTR`, close/flush errors;
- option parsing helpers;
- mode parser and mode printing;
- numeric parsing/formatting;
- path join, basename/dirname, long path helpers;
- directory walker and ancestor stack;
- user/group lookup cache growth;
- time formatting;
- signal name table and handlers.

## Closing the four "not verified" items

Run these checks and record the result in `CONFORMANCE.md`:

1. **`who` against a real system utmp file.**
   Compare `build/bin/who` and `/usr/bin/who` on `/var/run/utmp` and a copy of
   it for the default output and `-a -b -d -H -l -m -p -q -r -s -T -t -u`.
   Note that Fedora GNU `who` is linked with libsystemd and adds systemd login
   sessions, so direct default-output comparison can differ for that reason.
   Compare records present in the utmp file itself (use a small dumper with
   `getutxent`) and compare on a copy with `utmpxname`.
2. **`cp -R / targetdir` without copying the whole host root.**
   Use a bubblewrap (`bwrap`) mount namespace with a synthetic root as `/`:
   directories, files, hard links, FIFOs, absolute and relative symlinks,
   dangling links, a symlink loop, hidden files, newline and non-UTF-8 names,
   deep nesting, long names, and an unreadable directory. Put the destination
   outside the walked tree (or use an inherited directory fd via
   `/proc/self/fd/N`) so the copy cannot recurse into itself. Check exit
   status, error records, and a recursive comparison of the result. Separately
   test the real path `/` as a source operand (`cp / targetdir`) and a
   destination inside the source tree (this should be diagnosed, not loop).
3. **Very large float precision in `printf`.**
   Fix `emit_float` so it does not pass a precision near `INT_MAX` to
   `snprintf`. Cap the `snprintf` precision at the maximum number of
   nonzero decimal digits of a binary `long double` and stream zero padding,
   including exponent placement for `%e`/`%E`/`%g`/`%G` and `#`. Test
   `%.2147483647f`, `%.2147483647e`, `%.2147483647g`, `%#.2147483647g`,
   widths near `INT_MAX`, and `*` precision under a low `ulimit -v`. Compare
   small outputs with GNU.
4. **Other libc, 32-bit, BSD, and macOS builds.**
   Run locally what is available: GCC and Clang builds with `-Werror`,
   ASan/UBSan, and container images that exist (Alpine/musl, Ubuntu 32-bit, a
   local big-endian image if present). Record exact commands and results.
   Anything that needs a runner that is not available locally (macOS, BSD,
   remote CI) stays listed as not locally verified, with the CI workflow as
   the place it is covered.

## Exit criteria

- Every one of the 67 utilities has a completed review note with findings and
  their status.
- Each confirmed bug has a fix and a regression test.
- `WERROR=1 sh ./build.sh` succeeds with GCC and Clang.
- `run.sh`, `edge.sh`, `fuzz.sh`, `differential.sh`, and `traceability.sh`
  pass after the final change.
- ASan/UBSan with leak detection passes the main suites.
- The four previously unverified items have a recorded result, or a clear
  reason why they cannot be checked on this machine.
