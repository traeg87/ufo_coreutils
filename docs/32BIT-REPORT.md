# 32-bit build report

Plan: `docs/PLAN-32BIT.md`.

Status: complete for the local 32-bit x86 musl and glibc targets. The project
has local toolchain setup scripts (`setup-32-toolchain.sh` for musl,
`setup-32-glibc.sh` for glibc with ASan/UBSan), a separate GNU/BSD 32-bit
build tree (`build32/`), a 32-bit test run, a 32-bit sanitizer test run
(`tests/32bit-sanitizer.sh`), and a separate package
(`out/ufo-coreutils-32/`). The normal 64-bit build still works.

## Local toolchain

The host has no 32-bit glibc development files (`gnu/stubs-32.h`, `crt1.o`,
`crti.o`, `libgcc_s.so.1`, `/lib/ld-linux.so.2` are absent). The project uses
a local prebuilt i686 Linux musl cross toolchain instead. No host packages or
system files change.

Run:

```sh
sh ./setup-32-toolchain.sh
```

The script:

- Downloads `https://musl.cc/i686-linux-musl-cross.tgz` into `.toolchains/`
  and checks SHA-256
  `93bd5504d5d0349258c43d7a668b506acbd627d31c0843a96e4b4c47b27a0180`.
- Extracts the toolchain to `.toolchains/i686-linux-musl-cross/`.
- Writes `.toolchains/i686-musl-gcc`, a small wrapper around
  `i686-linux-musl-gcc`. For executable links the wrapper adds
  `--dynamic-linker=<project>/.toolchains/i686-linux-musl-cross/i686-linux-musl/lib/libc.so`
  because the host has no `/lib/ld-musl-i386.so.1`. Shared-library links omit
  that option.
- Compiles and runs a 32-bit probe to verify `sizeof(void *) == 4`.

`.toolchains/` is ignored by git. `build-32.sh` and `tests/32bit.sh` use
`.toolchains/i686-musl-gcc` automatically when it exists. Set `CC32` to use a
different 32-bit compiler. A built executable has the project-local
`.toolchains/.../lib/libc.so` path as its ELF interpreter, so rerun
`setup-32-toolchain.sh` and rebuild if the project directory moves.

## Local glibc 32-bit sysroot and sanitizer

The host also lacks the 32-bit glibc development files, and `sudo` needs a
password. `setup-32-glibc.sh` downloads Fedora i686 RPMs with `dnf` and
extracts them under `.toolchains/` without root or host changes:

- `glibc`, `glibc-devel`, `libgcc`, `libstdc++`, `libatomic` (32-bit headers,
  start files, C library, and support libraries).
- `libasan` and `libubsan` (32-bit ASan/UBSan runtime matching the host GCC
  16.2.1), plus `kernel-headers` (x86_64) for `<linux/...>` and `<asm/...>`.
- The script merges `/lib` into `usr/lib` in the sysroot, like Fedora, and adds
  unversioned linker names (`libasan.so`, `libubsan.so`, `libgcc_s.so`,
  `libatomic.so`, `libstdc++.so`).
- It writes `.toolchains/i686-glibc-gcc`, which runs host `gcc -m32` with
  `--sysroot`, local include/library paths, local `ld-linux.so.2`, and an
  RPATH to the sysroot. Compile-only and shared-library links omit the
  executable linker options.
- It verifies a 32-bit glibc probe and that the ASan heap-overflow probe and
  UBSan signed-overflow probe report errors.

Run:

```sh
sh ./setup-32-glibc.sh
CC32="$PWD/.toolchains/i686-glibc-gcc" WERROR=1 sh ./build-32.sh \
    --profile=gnu --out=build32-glibc
sh ./tests/32bit-sanitizer.sh
```

`tests/32bit-sanitizer.sh` builds `build32-san/` with
`-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer` and runs the
32-bit suites with `ASAN_OPTIONS=detect_leaks=1`.

## Local build and test results

Local host: x86_64 Linux (Fedora), gcc 16.2.1, glibc 2.43, with the local
i686 Linux musl toolchain above.

| Check | Result |
| --- | --- |
| `sh ./setup-32-toolchain.sh` | ready; probe `ptr=4 long=4 off_t=8 time_t=8` |
| `WERROR=1 sh ./build-32.sh --profile=gnu --out=build32` | passed; 118 files in `build32/bin` (116 commands, `[`, `libstdbuf.so`), all ELF32 |
| `sh ./tests/32bit.sh` | passed 147, failed 0 |
| `sh ./package-32.sh` | passed; `out/ufo-coreutils-32/`, 116 utilities, all ELF32 |
| `sh ./setup-32-glibc.sh` | ready; probe `ptr=4 long=4 off_t=4 time_t=4`; ASan and UBSan probes passed |
| glibc 32-bit build (`build32-glibc/`) | passed; 118 files, all ELF32; `LFS64=1`, `off_t=8`, `ino_t=8`, `time_t=4` |
| glibc 32-bit suites | `run` 440/0, `dropin` 348/0, `extra` 105/0, `edge` 90/0, `fuzz` 434/0, `profile` 4/0, `extra-diff` 297/0 (5 skipped), `differential` 129/0, `largefile` 21/0 |
| `sh ./tests/32bit-sanitizer.sh` | passed 136, failed 0; ASan+UBSan `build32-san/`, `ASAN_OPTIONS=detect_leaks=1` |
| `WERROR=1 sh ./build.sh` | passed; normal 64-bit build, 117 commands |
| 64-bit `tests/dropin.sh` | passed 348, failed 0 |
| 64-bit `tests/extra-diff.sh` | passed 295, failed 0, skipped 6 |

`tests/32bit.sh` covers:

- `config.mk` ABI fields and `LFS64=1` for the 32-bit compiler.
- GNU and BSD 32-bit builds in separate output trees.
- Every artifact in `build32/bin/` is ELF class 32.
- 3 GiB sparse-file checks through 32-bit `wc`, `stat`, `head`, and `tail`.
- `run`, `dropin`, `extra`, `edge`, `fuzz`, `profile`, `extra-diff`,
  `differential`, and `largefile` suites with `CU_BIN=build32/bin` and
  `CU_LIBSTDBUF=build32/bin/libstdbuf.so`.
- BSD profile suite with the BSD 32-bit tree.
- `package-32.sh` package contents and ELF32 checks.

The 32-bit run recorded `long=4 size_t=4 off_t=8 time_t=8 dev_t=8 ino_t=8
uid_t=4 gid_t=4 pid_t=4 ptr=4` and `LFS64=1`.

## 32-bit portability fixes found by the local run

- `configure`: the LFS probe compiled `probe.c` without the POSIX/XOPEN
  feature macros. glibc hides `realpath` and `sync` without them, so the probe
  failed and 32-bit glibc got `LFS64=0` and 32-bit `off_t`. The probe now uses
  the same feature flags as the build, and glibc gets `-D_FILE_OFFSET_BITS=64`
  with `LFS64=1` and 64-bit `off_t`/`ino_t`.
- `build-32.sh`: the `ar` command quoted the `lib_*.o` glob. It now lets the
  shell expand the object list, so archive creation works.
- `src/touch.c`: initialized base timestamps and copied `timespec` fields
  directly. This removes a `-Wmaybe-uninitialized` failure with 32-bit musl
  under `-Werror`.
- `src/date.c`: `print_format` replaced `%N` and `@TZ@` tokens with internal
  markers before calling `strftime`. musl `strftime` rejects `%N`, while glibc
  left it for the later replacement. RFC 3339 nanosecond output now works on
  both libc types.
- `src/numfmt.c`: when the C library has no locale grouping data (musl only
  provides the C locale), `--grouping` falls back to comma grouping for
  `en`/`en_*` numeric locales. C/POSIX locale output stays ungrouped.
- `src/hostid.c`: when `gethostid()` returns 0, it reads `/etc/hostid` and
  otherwise resolves the hostname IPv4 address with glibc's 16-bit rotate
  rule. This matches GNU `hostid` on musl, where `gethostid()` returns 0.

## Phase 1: build and probes

- `build-32.sh` selects `CC32` (local wrapper, explicit `CC32`, or
  `cc -m32`). It checks compile, link, run, and pointer size before building.
  A missing toolchain gives a clear error and exit status 1 before any output
  directory is created.
- `build-32.sh` writes only to `build32/` (`build32/bin`, `build32/obj`,
  `build32/libcu.a`, `build32/config.mk`) and never writes to `build/` or
  `out/ufo-coreutils/`. It accepts `--profile=gnu|bsd` and `--out=DIR`.
- `configure` records `ABI_RAW`, `ABI_LONG`, `ABI_SIZE_T`, `ABI_OFF_T`,
  `ABI_TIME_T`, `ABI_DEV_T`, `ABI_INO_T`, `ABI_UID_T`, `ABI_GID_T`,
  `ABI_PID_T`, `ABI_PTR`, and `LFS64`. It includes `CFLAGS` in the ABI and
  large-file probes, so `CFLAGS=-m32` records the 32-bit model. `--out=FILE`
  supports a separate config file.
- `configure` probes `sizeof(off_t) >= 8` with `_FILE_OFFSET_BITS=64` and
  records `LFS64=1` or `0`. `PFLAGS` still probes whether the LFS macro
  compiles.
- Every file in `build32/bin/` is checked to be ELF class 32 with `file` (or
  `readelf`). `build32/ELF32` marks the tree. `package-32.sh` repeats the check
  on the package copy.

## Phase 2: 32-bit assumptions

Audit findings:

- File sizes, counters, and offsets in `wc`, `head`, `tail`, `split`, `join`,
  `cut`, `csplit`, `od`, `stat`, `du`, `df`, `truncate`, `cmp`, `sort`, `seq`,
  and `dd` use `long long`, `unsigned long long`, `size_t`, or `off_t`, not
  plain `long`. Format strings use `%lld`/`%llu`/`PRI*64` or explicit casts.
- `configure` enables `_FILE_OFFSET_BITS=64` on 32-bit targets where it
  compiles. The 3 GiB sparse-file test covers signed 32-bit offset overflow.
- `time_t`: `date` and `touch` reject values that do not round-trip through
  `time_t`. On an ILP32 glibc build with 32-bit `time_t`, UTC values after the
  2038 boundary fail cleanly instead of wrapping. On this musl target `time_t`
  is 64-bit, so far-future dates work.
- `dev_t`/`ino_t`: `stat` and `ls` widen to `unsigned long long` and decode
  device major/minor from the stored `dev_t`; `ls` size and block output use
  widened types. Large device numbers are not truncated to 32-bit `long` for
  `%d`/`%i` output.
- `sort` memory accounting uses `size_t`; `split` counters use
  `unsigned long long`; `join` field numbers and `cut` ranges use
  `long long`. The new overflow checks reject values above 64-bit limits.
- `stty`, `who`, and `od` use ABI-sized types for `termios`, utmp fields, and
  64-bit address/data printing.
- `dd`: skip on a regular input file uses `lseek` instead of reading the
  skipped bytes. This lets `dd if=sparse3g bs=1 skip=2147483648 count=4` work
  quickly across the 2 GiB boundary. Non-seekable input keeps the read loop.

## Phase 3 and Phase 4: tests and package

| Target | Compiler / libc | ELF class | Test result | Notes |
| --- | --- | --- | --- | --- |
| x86 Linux ILP32 musl | local i686-linux-musl-gcc | ELF32 | passed (147/0) | GNU and BSD trees, suites, sparse file, package |
| x86 Linux ILP32 glibc | local i686 glibc sysroot, gcc `-m32` | ELF32 | passed | GNU suites, 3 GiB sparse file; `time_t=4`, `off_t=8` |
| 32-bit reference binaries (GNU/BSD) | host 64-bit reference | n/a | not run | comparison uses 64-bit host GNU binaries; output matches |
| 32-bit sanitizer run | local i686 glibc + `libasan`/`libubsan` | ELF32 | passed (136/0) | ASan+UBSan tree `build32-san/`, leak detection on |

Packaging (`package-32.sh`):

- Builds into `build32/` if needed, then copies `bin/` and `man/` to
  `out/ufo-coreutils-32/` (or a path argument). It never touches
  `out/ufo-coreutils/`.
- Checks every `src/*.c` utility is present, executable, and ELF class 32,
  checks the `[` alias and `libstdbuf.so` when present, and checks every manual
  page. It writes `MANIFEST` with the profile, ABI, counts, and lists.
- When the platform cannot build 32-bit binaries, it prints a clear
  `package-32: SKIP` warning and does not create a package.

Accepted differences: none are accepted for the tested musl target. Existing
accepted differences from `docs/DIFFERENTIAL.md` still apply to the shared code
and are not 32-bit-specific.
