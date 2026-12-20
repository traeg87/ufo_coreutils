# Plan: Coreutils from Scratch, POSIX.1-2024 Conformant and Portable

## 1. Goal

Build a clean-room set of command-line utilities that:

1. Conform to **POSIX.1-2024 (IEEE Std 1003.1-2024, Issue 8), Shell and Utilities volume** for every utility in scope.
2. Build and run on many POSIX systems with one code base.
3. Contain no copied code from GNU coreutils or other implementations.

The target is the subset of GNU coreutils that POSIX.1-2024 defines. The reference is the
POSIX.1-2024 text, not GNU behavior. GNU extensions are out of scope for version 1.0.

Reference: <https://pubs.opengroup.org/onlinepubs/9799919799.2024edition/utilities/contents.html>

## 2. Conformance Definition

A utility is "done" when all of these are true:

- It implements every option, operand, environment variable, output format, exit status, and
  signal rule on its POSIX.1-2024 page.
- It follows the XBD utility conventions: option syntax, `--` terminator, `-` operand rules,
  diagnostics on standard error, exit status rules.
- Each normative requirement (each SHALL) is listed in `docs/conformance/<utility>.md` and maps to at
  least one test.
- Its tests pass on all supported platforms (see section 6).
- It uses no non-POSIX API without a guarded fallback.
- It has a manual page that states POSIX behavior and any allowed variation.

Do not copy spec text into the repo (it is copyrighted). Store requirement IDs, links to section
anchors, and short paraphrases in our own words.

## 3. Scope

**In scope:** 66 POSIX.1-2024 utilities that are also GNU coreutils programs, plus `[` as an alias of
`test` (67 commands).

- **Text:** cat, comm, csplit, cut, expand, fold, head, join, nl, od, paste, pr, printf, sort, split,
  tail, tr, unexpand, uniq, wc
- **Files:** basename, chgrp, chmod, chown, cp, dirname, du, link, ln, ls, mkdir, mkfifo, mv,
  pathchk, readlink, realpath, rm, rmdir, touch, unlink
- **Checksums and compare:** cksum, cmp
- **Shell and process:** echo, env, expr, false, id, kill, logname, nice, nohup, pwd, sleep, tee,
  test, timeout, true, tsort, tty, uname, who
- **Time and terminal:** date, dd, stty
- **Disk:** df

**New in POSIX.1-2024 and included:** `readlink`, `realpath`, `timeout`.

**Out of scope:**

- GNU coreutils programs that are not in POSIX.1-2024: arch, base32, base64, basenc, chcon,
  chroot, dir, dircolors, factor, fmt, groups, hostid, hostname, install, md5sum, mknod, mktemp,
  nproc, numfmt, pinky, printenv, ptx, runcon, seq, sha*sum, shred, shuf, stat, stdbuf, sum, tac,
  truncate, uptime, users, vdir, whoami, yes. (`mknod` was removed from POSIX.1-2024.)
- POSIX utilities that are not coreutils: awk, sed, grep, find, xargs, diff, patch, make, sh, pax,
  gettext/msgfmt/ngettext/xgettext, and all shell built-ins.
- GNU extensions (`--help`, `--version`, long options, `-d` for date, `--color`, etc.). These can
  be added after 1.0 and must not change POSIX behavior.

## 4. Ground Rules

- **Clean room:** Write all code from the POSIX pages. Do not read or copy GNU coreutils source.
  Running reference binaries as black boxes for differential tests is allowed.
- **License:** Choose one permissive license at the start (recommended: MIT or BSD-2-Clause) so
  tests can use it freely. Put it in `LICENSE` before any code lands.
- **Language:** C17, one shared static library plus one executable per utility. No third-party
  libraries. Only the C standard library and POSIX interfaces.
- **Spec baseline first:** For every utility, read the 2024 page and its Issue 8 CHANGE HISTORY
  section. Record the deltas from Issue 7. The three new utilities start from the 2024 page only.
- **Extensions policy:** Default behavior is POSIX only. Extensions are a separate, optional layer
  after 1.0. Unspecified behavior follows common historical practice and is logged in
  `docs/DECISIONS.md`.
- **No scope creep:** A new flag or feature needs a POSIX citation or goes to `EXTENSIONS.md`.

## 5. Architecture

```
├── PLAN.md
├── LICENSE, README.md, PORTABILITY.md, CONFORMANCE.md
├── configure            # POSIX sh feature probe, writes config.h and config.mk
├── Makefile             # POSIX make syntax only (suffix rules, no GNU pattern rules)
├── include/             # public headers for the shared library
├── lib/                 # shared code (libcu.a)
│   ├── portable/        # all #ifdef and optional API fallbacks live here only
│   └── ...
├── src/<utility>/       # one directory or file per utility
├── docs/
│   ├── conformance/     # one requirement matrix per utility
│   ├── spec-notes/      # links, Issue 8 deltas, own summaries
│   └── DECISIONS.md
└── tests/
    ├── harness.sh       # POSIX sh harness
    ├── tools/           # small C helpers (byte compare, pty, error injection)
    └── cases/<utility>/ # test cases
```

**Program model.** Each utility is a function `int cu_<name>(int argc, char **argv)`. A small
`main` calls it and returns the status. Separate executables keep `argv[0]`, exit status, and
debugging simple. A multi-call binary can come later if size matters.

**Shared library modules:**

| Module | Responsibility |
| --- | --- |
| `error` | Diagnostics with the utility name, exit status classes, cleanup hooks |
| `opt` | POSIX `getopt` wrapper, option ordering rules, `--`, usage errors |
| `io` | Full read/write loops, EINTR retry, buffered input, close/flush error checks, `-` operand, binary safety |
| `str`, `num` | Dynamic strings, checked allocation, overflow-safe numeric parsing and formatting |
| `path` | basename/dirname rules, path join, long paths without PATH_MAX buffers |
| `fs`, `dirwalk` | stat/lstat wrappers, metadata copy, timestamps, iterative tree walk with cycle detection |
| `mode` | Octal and symbolic mode parser, mode-to-text for `ls` |
| `locale` | Per-utility locale setup, multibyte conversion, collation, display width |
| `users` | uid/gid to name lookup with numeric fallback |
| `time` | Time formatting/comparison helpers for date, ls, ls -l |
| `sig` | Signal name/number tables, `sigaction` wrappers, async-signal-safe cleanup |
| `exec` | fork/exec helpers for env, nice, nohup, timeout |
| `checksum` | POSIX CRC-32 for cksum, endian independent |

## 6. Portability Requirements

Portability is a design rule, not a late fix.

**Build targets (CI gates):**

- Linux with glibc (x86_64, aarch64)
- Linux with musl (Alpine)
- A 32-bit target (i386 or armhf) to test large-file handling
- FreeBSD, NetBSD, OpenBSD
- macOS (arm64)
- illumos (if runner time is available)
- Optional: qemu-user big-endian run (s390x or ppc64le is not big-endian; use s390x or ppc64) to
  catch byte-order bugs in cksum and od
- Compilers: recent GCC and Clang, with `-std=c17 -pedantic-errors -Wall -Wextra`, plus `-Werror`
  in CI

**Source rules:**

1. Use only C17 and POSIX interfaces. No GNU or Linux extensions, no compiler extensions
   (`__attribute__`, `__builtin_*`, statement expressions), no `alloca`, no VLAs.
2. Feature test macro: use `_POSIX_C_SOURCE 202405L` when the system headers accept it. The
   `configure` script probes this and falls back to `200809L` plus local fallbacks for POSIX
   2024 functions. Never define `_GNU_SOURCE`.
3. Newly standardized POSIX 2024 functions (for example `strlcpy`, `strlcat`, `asprintf`) are
   optional at build time. Wrap them with a local fallback in `lib/portable/`.
4. For 32-bit systems, enable large-file support (`-D_FILE_OFFSET_BITS=64`) when the system needs
   it. Use `off_t`, `intmax_t`, `uint64_t`; never assume `long` is 64-bit.
5. Do not assume `char` is signed, pointers are 64-bit, or the byte order. Access multi-byte data
   with shifts, not type punning.
6. No fixed-size buffers for paths, lines, or directory entries. No recursion on directory depth.
7. Banned by a lint script in CI: `<error.h>`, `<getopt.h>`, `getopt_long`, `fts(3)`, `/proc`,
   `/sys`, `/dev/fd`, `O_NOATIME`, `O_DIRECT`, `fallocate`, `d_type`, and any `#include <linux/...>`.
8. All `#ifdef` platform branches live in `lib/portable/`. Each optional feature has a portable
   fallback that works on the POSIX baseline. Examples: terminal width (try the ioctl, else use
   `COLUMNS`, else 80), `tail -f` (polling, not inotify), optional performance calls (never
   required for correctness).
9. File metadata: use `st_mtim` and `utimensat`. For `df` and `du`, use `statvfs` and `st_blocks`
   in 512-byte units; do not use Linux-only fields. For `chown` and `chmod` behavior, test as both
   root and non-root where possible.
10. Signals and I/O: `sigaction`, `EINTR` loops, async-signal-safe handlers, restore `SIGPIPE`
    behavior where the spec requires it. Check errors on final flush and close, not only on writes.
11. Character data: call `setlocale` for only the categories the utility page names. Handle missing
    locale data by continuing in the C locale. Use `mbrtowc`/`wcrtomb`, `strcoll`, and `wcwidth`;
    never assume UTF-8.
12. Do not implement your own collation. `sort`, `comm`, `uniq` (with `-i`), and `ls` must follow
    the system locale through libc. Tests must accept that order differs between systems.
13. Build and test scripts: POSIX `make` and POSIX `sh` only. No bashisms, no `sed -i`, no GNU
    `date -d`, no `readlink -f` in tests.
14. A behavior that POSIX leaves unspecified (output wording of diagnostics, formatting details)
    must not be required by our tests. Compare diagnostic presence and stream, not exact text.

**Portability checks in CI:**

- Build and full test run on each target above.
- Banned-API lint and a compile with no `_GNU_SOURCE`.
- `nm` check on binaries for accidental non-POSIX symbol use (best effort, Linux only).
- Run the locale and large-file test groups on every platform; run hardware-dependent tests
  (stty, root-only, tty) only where the platform supports them, with a clear skip marker.
- Sanitizer (ASan/UBSan) runs on Linux only, as a development gate.

## 7. Phases and Order of Work

Sizes: S = small, M = medium, L = large, XL = needs a design spike first. Order is chosen so the
shared library grows with real users and the risky utilities are found early.

### Phase 0 - Baseline and skeleton

- Repo, license, README, coding style, Makefile, `configure` probe, CI on the full platform matrix.
- Test harness with helpers: setup, run, assert status 0/1/2, assert stdout bytes, assert file
  bytes and mode, assert diagnostic present, skip conditions.
- Per-utility spec notes and requirement checklists for all 66 commands. Extract Issue 8 change
  history items. Build the traceability matrix template.
- Decision spikes (time-boxed prototypes, no merge needed): `sort` external merge and collation;
  `stty` termios mapping; `cp` recursive walk; `test` grammar; `ls` long format and columns.
- **Exit:** skeleton builds on every CI target; harness runs; `true` and `false` pass end to end on
  all targets; traceability templates exist.

### Phase 1 - Shared library and small utilities

- Build `error`, `opt`, `io`, `str`, `num`, `path`, `locale`, `sig` with unit tests.
- Utilities: true, false, echo, printf (M), pwd, basename, dirname, link, unlink, mkdir, rmdir,
  pathchk, sync, sleep, tty, logname, uname, tee, cat, head, wc (M), tsort (M).
- **Exit:** all listed utilities pass their requirement checklists on all targets.

### Phase 2 - File and process operations

- Build `fs`, `dirwalk`, `mode`, `users`, `exec`.
- Utilities: rm, cp (L, recursive and metadata), mv, ln, touch, chmod (M), chown, chgrp, mkfifo,
  readlink, realpath, id (M), who (M), kill (M), nice, nohup, env (M), timeout (M).
- **Exit:** recursion, symlink, cycle, permission, and metadata-preservation tests pass on all
  targets.

### Phase 3 - Text, sorting, and parsing

- Utilities: cmp, comm, cut, paste, join (M), fold, expand, unexpand, tr (M), nl, uniq, split (M),
  csplit (L), od (L), cksum, pr (M), tail (M, including follow), sort (XL), expr (L), test/[ (L).
- **Exit:** parser fuzz tests run clean; locale tests pass in C and UTF-8 locales; all checksum
  and binary-data tests pass on little- and big-endian targets.

### Phase 4 - Disk, time, and terminal

- Utilities: ls (XL), du (L), df (L), date (L), dd (L), stty (XL).
- **Exit:** long-format and column output match the spec; timezone and locale tests pass; `stty`
  passes on real and pseudo terminals on every platform; `dd` statistics formats are correct.

### Phase 5 - Conformance hardening and release

- Full requirement audit: every SHALL mapped to a test; fill all gaps.
- Edge-case matrix fully covered (see section 8).
- Differential runs against host reference tools (GNU, BSD, macOS) on the same platform and
  locale. Triage every difference as bug, allowed variation, or unspecified behavior. Log it.
- Performance pass on streaming paths: cat, wc, head, tail, cp, split, sort. Compare against host
  tools; fix algorithmic problems only, no platform-specific fast paths required.
- Documentation: man pages, README, PORTABILITY.md, CONFORMANCE.md, DECISIONS.md, EXTENSIONS.md.
- Release 1.0 tag. Extensions work starts after this, in a separate branch.

## 8. Test and Conformance Strategy

**Test layers:**

1. **Unit tests** for shared modules: option parsing, numeric overflow, mode parsing, path rules,
   multibyte and width helpers, checksum, time helpers.
2. **Golden tests per utility**, one file per requirement group. Inputs and expected results come
   from the spec, written by hand. No dependency on host utility output formats.
3. **Edge-case suites:**
   - Inputs: empty, missing final newline, NUL bytes, very long lines, files over 2 GiB (sparse
     creation), binary data, invalid multibyte sequences, non-ASCII file names, deep directories
     (path longer than PATH_MAX), dangling and looping symlinks, hard links, FIFOs.
   - Arguments: every option alone and in combinations, option/operand interleaving, `--`, `-`,
     repeated options, missing operands, unknown options, invalid numbers, overflow values.
   - Environment: C and UTF-8 locales, `LC_ALL`, `TZ`, `TMPDIR`, `COLUMNS`, unset variables.
   - Failures: closed stdin, reader that closes the pipe (SIGPIPE), write errors via a full file
     or `RLIMIT_FSIZE`, unreadable files, read-only directories, non-root vs root, signals during
     long operations.
4. **Fuzzing** (dev-time, clang libFuzzer or a simple random driver) for every parser: mode
   strings, `dd` operands, `od` format strings, `date` format strings, `test`/`expr` expressions,
   `tr` sets, `sort` key specs, `split`/`csplit`/`pr`/`nl` arguments.
5. **Differential tests:** run our binary and a host reference on generated inputs; compare exit
   status, stdout bytes, and file effects. Never compare diagnostic wording. Keep a triage list.
6. **Traceability:** `docs/conformance/<utility>.md` lists requirement ID, spec anchor, test
   name, status. CI counts unmapped requirements and fails if an in-scope utility has any.

Determinism: tests must use fixed inputs and must not depend on wall-clock time, terminal width,
host collation, or root access, unless the test targets that feature explicitly. Time and tty tests
use injected clocks or a pseudo-terminal helper from `tests/tools/`.

## 9. Risks and Mitigations

| Risk | Mitigation |
| --- | --- |
| Large utilities (ls, sort, stty, cp, test, expr, od, date, dd) take most of the time | Do design spikes in Phase 0; schedule them early; keep helpers shared |
| Locale and collation differ by platform | Delegate to libc; test C locale strictly and other locales structurally |
| Accidental GNU/Linux dependency | Banned-API lint, no `_GNU_SOURCE`, CI on BSD/macOS/musl from day one, isolated `portable/` layer |
| Spec ambiguity and unspecified behavior | Log each decision in DECISIONS.md with a reference; prefer common practice; keep it out of conformance tests |
| License contamination from GNU code or tests | Clean-room rule; no GNU source or test files in repo; review check on every change |
| Permission, root, and hardware tests flaky or missing | Explicit skip markers; run privileged groups only on capable runners |
| Write and cleanup errors hidden by buffering | `io` module checks flush, close, and unlink results; error-injection tests |
| Scope creep into extensions | Gate: no non-POSIX feature before 1.0; EXTENSIONS.md backlog |

## 10. Per-Utility Definition of Done (Checklist)

1. All options, operands, environment variables, and exit statuses from the 2024 page implemented.
2. Requirement list written with spec anchors; every item has a test.
3. Error paths: missing file, invalid option, invalid operand, I/O failure, partial output.
4. Edge cases from section 8 covered for this utility.
5. Signal behavior matches the ASYNCHRONOUS EVENTS section.
6. Locale categories limited to the ones the page names.
7. Portability review: no banned API, no platform branch outside `portable/`.
8. Manual page written; `--` and option rules correct; usage message on error goes to stderr.
9. Differential run against at least two reference implementations, differences triaged.
10. Passes on every CI target; requirement matrix has no open item.

## 11. First Tasks

1. Create LICENSE, README, PLAN, and CI skeleton.
2. Write `configure` probes (feature test macro, large files, optional functions) and a POSIX
   Makefile for the library plus one utility.
3. Build the test harness and its C helper.
4. Extract the spec baseline for `true`, `false`, `echo`, `basename`, `dirname`, `cat`, `head`,
   `wc`, and the shared utility conventions chapter.
5. Start the shared library with `error`, `opt`, and `io`.
6. Run the first utility (`true`) through the full pipeline on all CI targets.
