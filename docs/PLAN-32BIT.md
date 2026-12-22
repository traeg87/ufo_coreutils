# Plan: 32-bit builds of `ufo-coreutils`

Status: complete for the local 32-bit x86 musl and glibc targets; see
`docs/32BIT-REPORT.md`. Phase 1 build/configure/ELF checks and Phase 4
separate packaging are implemented. Phase 2 audit is complete with large-file,
time boundary, parser overflow, and `dd` seek fixes/tests. `setup-32-toolchain.sh`
installs a local i686 Linux musl cross toolchain under `.toolchains/`, and
`setup-32-glibc.sh` installs a local i686 glibc sysroot with the 32-bit
ASan/UBSan runtime. Phase 3 runtime verification passes locally
(`tests/32bit.sh`: 147 passed, 0 failed; glibc build and suites pass;
`tests/32bit-sanitizer.sh`: 136 passed, 0 failed) and `package-32.sh` creates
`out/ufo-coreutils-32/`. The 32-bit Linux CI job runs `tests/32bit.sh` and
`package-32.sh` with gcc-multilib.

## Goal

Build and test 32-bit versions of all utilities. The result must be a separate
32-bit package that matches the same GNU or BSD profile behavior as the main
build. It must not replace the normal build.

## Method

Use the same white-room and black-room method as `docs/PLAN-DROPIN.md`:

- **White room:** use POSIX, public manuals, ABI documents, and compiler
  documentation only. Never read GNU or BSD source code or test suites. Write
  all code, spec notes, and checks ourselves.
- **Black room:** compare stdout bytes, exit status, and file effects against
  32-bit reference binaries in the selected profile. Pin the reference version
  and platform. Record every difference in `docs/extra/DIFFERENTIAL.md`.
- Every 32-bit-specific change gets a spec note, checklist update, manual-page
  update where needed, own test, and black-room comparison.

## Targets

- 32-bit x86 Linux (ILP32) with glibc, using `-m32`.
- 32-bit x86 Linux with musl, using the musl 32-bit toolchain.
- 32-bit ARM ELF EABI if a runner is available.
- 32-bit FreeBSD or NetBSD if the profile work requires a 32-bit BSD target.
- Optional 32-bit big-endian build through the existing qemu-user CI runner.

## Phase 1: Build and feature probes (implemented)

- Add a build profile or script, for example `sh ./build-32.sh`, that uses
  `CC="${CC:-cc} -m32"` and writes to `build32/bin/`.
- Extend `configure` to record the ABI model: `sizeof(long)`, `sizeof(size_t)`,
  `sizeof(off_t)`, `sizeof(time_t)`, `sizeof(dev_t)`, `sizeof(ino_t)`, and
  `sizeof(uid_t)`.
- Probe for 64-bit file offsets (`_FILE_OFFSET_BITS=64`). Check large-file
  support and `mmap`/`stat` struct layouts.
- Check compiler, linker, and 32-bit C library before building. Fail with a clear
  message when 32-bit headers or libraries are missing.
- Label artifacts so 32-bit files cannot be installed over 64-bit files. Add
  `file`-based checks for ELF class 32.

## Phase 2: Remove 32-bit assumptions (audit and tests implemented; runtime verified locally on musl and glibc)

- Check every use of `long`, `unsigned long`, `size_t`, `off_t`, `time_t`,
  `dev_t`, `ino_t`, `uid_t`, and pointer-to-integer casts.
- Check `printf` format strings and `%zu`/`%jd` usage for ILP32 builds.
- Check file sizes above 2 GiB, negative offsets, sparse files, and large block
  counts. Add tests that create sparse files and use `head -c`, `tail -c`,
  `dd`, `stat`, `wc`, `du`, and `split`.
- Check `time_t` limits, `date`, `sleep`, `timeout`, `touch`, and file
  timestamps before and after the 32-bit epoch boundary. Use portable
  comparison and reject unsupported ranges cleanly.
- Check device-number decoding in `ls`, `stat`, and `mknod` for the target ABI.
- Check `sort` memory accounting, `split` counters, and `join`/`cut` field
  numbers for overflow.
- Check `stty`, `who`, and `od` output on the 32-bit ABI.

## Phase 3: Tests and black-room comparison (local musl, glibc, and sanitizer runs passed; glibc CI job extended)

- Run the same suites against 32-bit binaries: `run`, `edge`, `fuzz`,
  `traceability`, `extra`, `dropin`, `differential`, and `extra-diff`.
- Run sanitizer builds where the target supports them; otherwise run with
  bounds-checking compiler warnings and leak checks. Implemented via
  `tests/32bit-sanitizer.sh` with the local i686 glibc sysroot and ASan/UBSan
  runtime.
- Compare 32-bit binaries with 32-bit host reference binaries for both profiles.
  If a reference binary is missing, skip and record the skip in the triage file.
- Add a report `docs/32BIT-REPORT.md` with target, compiler, libc, ELF class,
  test results, skips, and accepted differences.

## Phase 4: Package and release (scripts implemented; local package created and checked)

- Produce a separate artifact, for example `out/ufo-coreutils-32/`, with
  `bin/` and `man/`. Do not mix 32-bit files with the main install tree.
- Add a manifest check that every utility is present and is ELF class 32.
- Add a clear not-supported warning for platforms where a 32-bit target cannot
  run.
- Mark the plan complete only after the 32-bit test report passes for at least
  one Linux glibc target and one musl target, or records a valid platform skip.
