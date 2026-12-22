# Plan: extra utilities common to GNU and BSD coreutils

This plan covers non-POSIX utilities that are present in both GNU coreutils
and the FreeBSD base system, and that `ufo-coreutils` does not implement yet.
It uses a white-room and black-room method.

Status: executed. All 23 utilities are implemented, with spec sheets in
`docs/extra/`, conformance checklists in `docs/conformance/`, manual pages in
`man/`, white-room tests in `tests/extra.sh`, and black-room tests in
`tests/extra-diff.sh`. See `docs/extra/DECISIONS.md` and
`docs/extra/DIFFERENTIAL.md`.

Scope rule:

- The utility must be a program in GNU coreutils and in the FreeBSD base
  system (the BSD reference for this plan).
- BSD extras are out of scope: `col`, `colcrt`, `colrm`, `column`, `hexdump`,
  `look`, `rev`, `ul`, `wall`, and other tools from the `bsdextrautils` group.
- GNU-only programs are out of scope, and so are programs that only exist in
  other BSDs or macOS but not in FreeBSD base.
- POSIX utilities are already covered. `mknod` is included because both GNU
  and BSD provide it, even though POSIX.1-2024 removed it.

## 1. Method

### White room (specification side)

- Use only public documentation: GNU coreutils manual pages, FreeBSD manual
  pages, POSIX/XBD conventions, and standards for hash algorithms (RFC 1321
  for MD5, FIPS 180-4 for SHA-1/SHA-2).
- Do not read GNU, BSD, or macOS utility source code or test suites. Do not
  copy their text, tables, or code.
- Write a short spec sheet for each utility in `docs/extra/<name>.md`:
  synopsis, options to implement, operands, environment, output format, exit
  status, error cases, and portability limits. Use our own words.
- Derive golden tests from these spec sheets before running any reference
  binary. Hash tests use published test vectors.

### Black room (behavior side)

- Run reference binaries as black boxes only: give inputs and compare stdout
  bytes, exit status, and file system effects. Ignore diagnostic wording.
- Use local GNU tools and the BSD runners already in CI (FreeBSD, NetBSD,
  OpenBSD, macOS). If a reference binary is not available on a host, skip the
  case and record the skip.
- Put every comparison result and difference in `docs/extra/DIFFERENTIAL.md`.
  Classify each difference as: bug, GNU extension, BSD extension, specified
  platform difference, or unspecified behavior.
- A black-box observation never becomes copied source or copied tests. It
  only becomes a new requirement or a fix to our own code.

### Interface rule when GNU and BSD differ

The utilities exist in both systems, but some options and default formats
differ (for example `stat -f` and `hostname` flags). For each utility:

1. Implement the behavior that GNU and BSD agree on.
2. Prefer the GNU coreutils option meaning and default output when they
   conflict, because GNU coreutils is the naming reference for all planned
   names.
3. Accept a BSD-only option only when it does not collide with a GNU option.
4. Record every conflict and choice in `docs/extra/DECISIONS.md` and keep the
   default behavior covered by tests that do not depend on host output.

## 2. Candidate set (23 commands)

Presence checked against the GNU coreutils program list and the FreeBSD
`bin`, `sbin`, `usr.bin`, and `usr.sbin` makefiles.

| Group | Utilities | Main work |
| --- | --- | --- |
| Simple text and process | `yes`, `printenv`, `nproc`, `hostname`, `sum` | option parsing, repeated writes, environment, CPU count, host name, legacy 16-bit checksum |
| Identity and sessions | `groups`, `whoami`, `users` | share logic with `id`; `utmpx` parsing like `who` |
| Files and names | `mktemp`, `fmt`, `seq`, `truncate` | template creation, paragraph formatting, number sequences, size parsing |
| Metadata and install | `stat`, `install`, `mknod`, `chroot` | format strings, copy plus metadata, device nodes, root-only directory switch |
| Digest sums | `md5sum`, `sha1sum`, `sha224sum`, `sha256sum`, `sha384sum`, `sha512sum` | shared hash module, check-file format, binary/text mode, streaming I/O |
| Loader and buffering | `stdbuf` | design spike for a shared preload library; fall back to documented error when unavailable |

### Excluded

- GNU-only: `arch`, `b2sum`, `base32`, `base64`, `basenc`, `chcon`, `dir`,
  `dircolors`, `hostid`, `numfmt`, `pinky`, `ptx`, `runcon`, `shred`, `shuf`,
  `tac`, `vdir`. `base64` exists in NetBSD and OpenBSD but not in FreeBSD
  base, so it stays out until the scope rule changes.
- BSD game, not a base utility: `factor` (`usr.bin/factor` is built only with
  `MK_GAMES`).
- BSD extras and non-coreutils tools: `col`, `colrm`, `column`, `hexdump`,
  `look`, `rev`, `wall`, `ul`, `getopt`, `logger`, `script`, `time`, `jot`,
  `lam`, `units`, `vis`, `unvis`, `whereis`, `which`.
- `uptime`: GNU coreutils and macOS have it, but FreeBSD base does not.
- Already implemented or aliases of implemented tools: all 67 POSIX commands
  (`id` supplies the shared code for `groups` and `whoami`).

`install` is built by FreeBSD `xinstall`; `groups` and `whoami` are hard links
to FreeBSD `id`; the six `*sum` digest names are hard links to FreeBSD `md5`;
`sum` is a link to FreeBSD `cksum`. These count as base utilities.

## 3. Phases

### Phase 0 - Baseline, harness, and spec sheets

- Add `docs/extra/` for spec sheets, decisions, and differential triage.
- Add `tests/extra.sh` for the new tools and register it in CI and the `check`
  target. Keep existing `run.sh`, `edge.sh`, `fuzz.sh`, `differential.sh`, and
  `traceability.sh` passing.
- Update the traceability gate so every new utility has a spec sheet, a manual
  page, and a requirement-group matrix.
- Add `tests/extra-diff.sh`: run our binary and a reference binary given by an
  environment variable on the same inputs. Compare stdout bytes, status, and
  file effects only. Skip cleanly when a reference is missing.
- Confirm reference binaries and versions on the Linux, FreeBSD, NetBSD,
  OpenBSD, and macOS CI jobs.
- Exit: empty harness builds with `WERROR=1`, skips when references are
  missing, and existing suites pass unchanged.

### Phase 1 - Simple text, process, and identity tools

- `yes`: repeated line write, SIGPIPE, write errors, `--` and option-like
  arguments.
- `printenv`: list environment, named variables, missing names return 1.
- `nproc`: CPU count, bounded values, environment overrides that GNU supports,
  and fallback when the system call is absent.
- `hostname`: get and set host name; share `uname` rules; root-only set paths
  are tested only when permitted.
- `sum`: BSD 16-bit checksum and block counts, `-r`, `-s`, multiple files and
  stdin; share the read loop with `cksum`.
- `groups`, `whoami`: reuse `id` lookup and formatting code; add aliases in
  the build and manual pages.
- `users`: read `utmpx` with the `who` backend and print login names.
- `mktemp`: `-d`, `-q`, `-t`, `-u`, template rules, six-X minimum, `TMPDIR`,
  secure creation with `O_EXCL`, cleanup on failure.
- `seq`: integer and floating forms, padding, `-s`, `-w`, `-f`, equal first
  and last, negative increments, NaN and infinity errors, huge values.
- `fmt`: paragraph fill, width and goal, `-b`, `-c`, `-p`, `-s`, `-u`, `-w`,
  `-t`, indentation, sentence spacing, UTF-8 width through `wcwidth`.
- Exit: all phase utilities pass white-room golden tests and local GNU
  black-room comparison; root-only cases skip cleanly.

### Phase 2 - Metadata and installation tools

- `truncate`: `-s` size parsing (`K`, `M`, `G`, `T`, `P`, `E`, `Z`, `Y`, `B`,
  `+`, `-`, `/`, `%`), `-c`, `-o`, multiple files, sparse-safe behavior.
- `stat`: default format, `-c` format parsing, `-t` terse mode, `-L`, `-f`
  handling per the interface rule, file modes, links, device nodes, block
  counts, time stamps, `--` and `-` operand rules.
- `mknod`: regular, character, block, and FIFO types; mode parsing through
  `cu_parse_mode`; major/minor parsing; permission and root-only tests.
- `chroot`: `--userspec`/`--groups` if selected from the GNU interface,
  `--skip-chdir`, command lookup, `chdir("/")`, exit status 125/126/127,
  error handling after switch; root-only tests in a temporary tree.
- `install`: `-d`, `-D`, `-m`, `-o`, `-g`, `-s`, `-p`, `-t`, `-T`, `-C`,
  multiple sources, destination directory rules, copy plus metadata using
  shared `cp`/`chmod` helpers, strip option behind a guarded fallback.
- Exit: file effects match for mode, owner when permitted, timestamps, links,
  and failure cleanup.

### Phase 3 - Digest sums

- Add a shared hash module with MD5, SHA-1, SHA-224, SHA-256, SHA-384, and
  SHA-512. Build from the published algorithms and test vectors; use byte
  shifts for endian independence.
- Implement one shared driver for the six commands: streaming read loop,
  `-b`, `-t`, `-c` check mode, `-w`/`-s` check warning behavior, escaped file
  names in check lists, binary/text input, multiple files, stdin, missing
  files, and exit status 0/1.
- Keep compile-time or table code for each algorithm small and shared; no
  third-party crypto library.
- White-room tests: empty input, "abc", long multi-block vectors, streaming
  with short reads, big-endian assumption checks.
- Black-room tests: GNU `md5sum` and friends, FreeBSD `md5sum`/`sha*sum`
  names on CI, check-file formats produced by each reference.
- Exit: all six pass published vectors and differential checks on Linux,
  FreeBSD, NetBSD, OpenBSD, macOS, 32-bit, musl, and big-endian runners.

### Phase 4 - `stdbuf` design spike

- First write a design note: on GNU/glibc, `stdbuf` sets environment variables
  that make the child load our small shared library at startup and adjust
  stdio buffering. On FreeBSD the reference uses `libstdbuf`; check whether a
  local shared library with `LD_PRELOAD` works on the CI systems.
- Decide the supported platforms. If the build platform cannot build a shared
  library, the command must report a clear error and exit nonzero.
- Implement a separate shared object only for the preload path; keep the main
  utilities static as today.
- Options: `-i`, `-o`, `-e` with `L` (line), number (bytes), `0` (unbuffered),
  default unchanged; reject invalid values; pass the utility status through.
- Tests: status and buffering behavior through a pipe and file, not timing
  tricks; differential runs on Linux and the BSD runners.
- Exit: works on platforms with shared-library preload support, or exits with
  a documented error elsewhere.

### Phase 5 - Hardening, docs, and acceptance

- Add manual pages in `man/` and spec sheets in `docs/extra/` for all 23
  commands.
- Add edge and fuzz cases: empty input, no final newline, NUL bytes, very
  long lines, huge numbers, invalid options, `--`, `-` operand, `/dev/full`,
  closed stdin/stdout, SIGPIPE, read-only and missing files, non-UTF-8 names,
  C and UTF-8 locales, root vs non-root.
- Run ASan/UBSan with leak detection on the new tests.
- Run full matrix: `WERROR=1 sh ./build.sh`, GNU gcc/clang, 32-bit, musl,
  FreeBSD, NetBSD, OpenBSD, macOS, big-endian qemu.
- Update `README.md`, `EXTENSIONS.md`, `CONFORMANCE.md`, and the review notes
  for new shared library code.

## 4. Per-utility definition of done

1. Spec sheet in `docs/extra/<name>.md` cites the GNU and BSD manuals and
   lists options, operands, environment, output, exit status, and limits.
2. No reference source or test file was read or copied.
3. Dynamic memory only for paths, lines, and lists; no fixed path buffers;
   no recursion on directory depth.
4. Short reads/writes, `EINTR`, final flush, close, and unlink errors are
   checked; numeric parsing is range checked; locale use is explicit.
5. White-room golden tests cover every option and error class; black-room
   triage is recorded in `docs/extra/DIFFERENTIAL.md` with every difference
   closed as bug, extension, platform difference, or accepted.
6. Manual page exists; traceability matrix is complete.
7. Builds and passes on all CI targets; root-only and host-specific tests
   skip with a reason.
8. Existing 67 POSIX tools and their tests keep passing.

## 5. Risks and mitigations

| Risk | Mitigation |
| --- | --- |
| License contamination from GNU/BSD code or tests | White-room rule: docs and public standards only; black-room compare outputs, never read source; record rule in every spec sheet |
| GNU and BSD option conflicts (`stat -f`, `hostname`, `install`) | Interface rule in section 1; decide per option in `DECISIONS.md`; test each reference with its own flags for common cases |
| `stdbuf` needs shared-library loading and can fail on static/minimal systems | Do a design spike first; document platform support; return a clear error when unsupported |
| Root-only utilities (`chroot`, `mknod`, `hostname` set) are untestable in normal CI | Test argument parsing and error paths as non-root; run permitted cases in root containers or skip with reason |
| Hash implementations have tricky padding and block sizes | Use published test vectors for every algorithm; streaming and multi-block tests; big-endian CI |
| `stat`/`fmt`/`seq` formatting differs between references | Golden tests from our spec; black-room differences triaged, not copied blindly |
| New tests slow or break existing traceability | New `tests/extra.sh`, explicit `extra-diff.sh`; update traceability gate in Phase 0 |
| Scope creep into BSD extras or GNU-only tools | Candidate table is closed; new names need a change to this plan and a FreeBSD base + GNU coreutils citation |

## 6. Order of first tasks

1. Write `docs/extra/` index and the 23 spec-sheet skeletons with manual
   links and option lists.
2. Add `tests/extra.sh` and `tests/extra-diff.sh` skeletons and CI hooks.
3. Implement `yes`, `printenv`, `nproc`, `hostname` and their tests.
4. Implement `groups`, `whoami` from `id`, and `users` from the `who` utmpx
   reader.
5. Implement `sum`, `mktemp`, `seq`, `fmt`, `truncate`.
6. Start `stat` and `install`, then `mknod` and `chroot`.
7. Build the hash module and the six `*sum` commands.
8. Run the `stdbuf` spike last.
