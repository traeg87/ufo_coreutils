# Portability notes

The source follows the portability rules in `PLAN.md`: C17 plus POSIX interfaces,
with no GNU/Linux-only API required for correctness.

## Build system

- `configure` is POSIX `sh`. It probes:
  - `_POSIX_C_SOURCE=202405L` and falls back to `200809L` if the headers reject it.
  - `_XOPEN_SOURCE=800`, then `700`, if needed for `realpath`/`sync` visibility.
  - `-D_FILE_OFFSET_BITS=64` for 32-bit systems; omitted if unsupported.
  - `utmpx` support used by `who`: `<utmpx.h>` and `struct utmpx.ut_type`
    (`CU_HAVE_UTMPX`), `ut_exit` field names (`e_termination` or glibc's
    `__e_termination`), `ut_host` presence, and link-visible `utmpxname`.
    The results are recorded as `CU_HAVE_UTMPX`, `CU_UT_EXIT_FIELDS`,
    `CU_HAVE_UT_HOST` and `CU_HAVE_UTMPXNAME` in `config.mk` (`FEATURES`).
- `build.sh` and `Makefile` use POSIX `sh` and POSIX `make` syntax.
- Compiler flags: `-std=c17 -D_POSIX_C_SOURCE=... -D_XOPEN_SOURCE=... $LFS -Iinclude
  -O2 -g -Wall -Wextra -Wpedantic` (plus `-Werror` when `WERROR=1`).
- `_GNU_SOURCE` is never defined. No GNU `getopt_long`, no `<error.h>`, no `fts(3)`,
  no Linux-only filesystem calls, no `/proc` dependency for correctness (only `df`
  reads `/proc/self/mounts` as one of two mount-table fallbacks).

## Platform-specific code

Optional interfaces are guarded and have a portable fallback or a documented
platform encoding:

| Area | File(s) | Guard / fallback |
| --- | --- | --- |
| Nanosecond timestamp fields | `include/cu.h` | `CU_ST_ATIM`/`CU_ST_MTIM` use `st_atim`/`st_mtim` where available; Apple uses the portable `st_atime`/`st_mtime` seconds because strict POSIX headers on macOS expose neither `st_atim` nor `st_atimespec`. |
| Device number decoding for `ls -l` | `src/ls.c` | `<sys/sysmacros.h>` `major()`/`minor()` on Linux/glibc/musl. FreeBSD, macOS and other BSDs use `dev_major()`/`dev_minor()` decoding with the platform's `dev_t` layout, because those headers hide `major()`/`minor()` under strict POSIX macros. |
| Window size (`rows`/`cols`, `ls` columns) | `src/stty.c`, `src/ls.c` | `#ifdef TIOCGWINSZ` / `TIOCSWINSZ`; otherwise `COLUMNS` or 80 columns / unsupported report. |
| Optional termios flags and control characters | `src/stty.c` | `OLCUC`, `IMAXBEL`, `IUTF8`, `VEOL2`, `VRPRNT`, `VDISCARD`, `VWERASE`, `VLNEXT`, `VREPRINT`, `ECHOCTL`, `ECHOKE`, `IXANY`, high baud rates (`B57600`, ...) are compiled only when defined. |
| Systems without `utmpx` (OpenBSD) | `src/who.c` | When `<utmpx.h>`/`struct utmpx` is unavailable, configure leaves `CU_HAVE_UTMPX=0`; `who` includes `<utmp.h>` and reads `struct utmp` records directly (`ut_line`, `ut_name`, `ut_host`, `ut_time`). Default, `-q`, `-m`, `-H`, `-T`, `-u` and alternate files work; record-type options (`-b/-d/-l/-p/-r/-t`, `-a` special types) have no type information and print no typed records. |
| Alternate utmp file (`who file`) | `src/who.c` | Configure probes for a linkable `utmpxname()` (`CU_HAVE_UTMPXNAME`); where absent, `who file` reports "not supported". `ut_user`/`ut_line`/`ut_host` sizes use `sizeof` the struct fields, not `UT_*SIZE` macros. |
| `utmpx` exit-status fields | `src/who.c` | Configure probes for `ut_exit.e_termination`/`e_exit` (`CU_UT_EXIT_FIELDS=1`) or glibc's `__e_termination`/`__e_exit` (`=2`). macOS and FreeBSD expose neither under strict POSIX macros, so the exit field is omitted there. |
| `utmpx` host field | `src/who.c` | Configure probes for `ut_host` (`CU_HAVE_UT_HOST`). FreeBSD hides `ut_host` under strict POSIX macros; host display is omitted there. |
| Optional `utmpx` record types | `src/who.c` | `RUN_LVL`, `NEW_TIME`, `OLD_TIME` fall back to the traditional numeric constants when hidden by strict feature macros. |
| Floating-point duration validation | `src/sleep.c`, `src/timeout.c` | Uses comparison with a 1e15 bound and NaN rejection (`!(v >= 0)`) instead of `isfinite()`, so no `-lm` link dependency is needed. |
| `major`/`minor`, high baud constants | other modules | Only ISO C17 and POSIX.1-2008/2024 interfaces (`getopt`, `getline`, `stat`/`lstat`, `opendir`/`readdir`, `termios`, `utmpx`, `regex`, `statvfs`, `clock_settime`, `sigaction`, `fork`/`exec`, `strcoll`, `setlocale`, `regcomp`, `mbrtowc`, `wcwidth`, ...). |

## Assumptions avoided

- 64-bit `long`: offsets and sizes use `off_t`, `long long`, `unsigned long long`,
  `size_t`, `intmax_t`.
- Signed `char`: byte classification casts to `unsigned char`.
- Host byte order: checksums and output formatting use arithmetic, not type punning.
- Fixed-size path buffers: paths and lines are allocated dynamically (except small
  buffers in `who` for `/dev/<line>` sized 512 and the fixed `utmpx` fields).

## Verified environments

- Fedora Linux (x86_64), gcc 16.2.1, glibc: `WERROR=1 sh ./build.sh` succeeds and
  `sh tests/run.sh` passes 383/383 assertions.
- Fedora Linux, ASan/UBSan build with `ASAN_OPTIONS=detect_leaks=1`:
  `sh tests/run.sh` passes 383/383 with no reported leaks or sanitizer errors.
- `tty`, `stty` (`-a`, `-g` save/restore, separate operands) and `nohup` with a
  terminal were exercised on a pseudo-terminal via Python's `pty` module; the same
  checks are in `tests/run.sh` when `python3` is available.
- The CI matrix in `.github/workflows/ci.yml` builds and runs the suite on Linux
  gcc, Linux clang, 32-bit Linux, Linux arm64, Alpine/musl, ASan/UBSan, macOS,
  FreeBSD, NetBSD, OpenBSD and big-endian s390x (qemu-user). All eleven jobs pass
  at the 1.0 release; check the repository Actions page for the latest run.

## Known porting risks

- Locale-dependent output widths in `ls` and collation in `sort`/`comm`/`join`/`uniq`.
- `utmp`/`utmpx` field behavior and alternate-file support on BSD/macOS.
- `stty` flag sets and baud constants differ between systems; optional flags are
  compiled only where defined.
- `pr`/`od` formatting details may differ on unusual libcs.
- `touch -d` local-time conversion depends on the system timezone database.
