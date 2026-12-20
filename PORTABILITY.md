# Portability notes

The source follows the portability rules in `PLAN.md`: C17 plus POSIX interfaces,
with no GNU/Linux-only API required for correctness.

## Build system

- `configure` is POSIX `sh`. It probes:
  - `_POSIX_C_SOURCE=202405L` and falls back to `200809L` if the headers reject it.
  - `_XOPEN_SOURCE=800`, then `700`, if needed for `realpath`/`sync` visibility.
  - `-D_FILE_OFFSET_BITS=64` for 32-bit systems; omitted if unsupported.
- `build.sh` and `Makefile` use POSIX `sh` and POSIX `make` syntax.
- Compiler flags: `-std=c17 -D_POSIX_C_SOURCE=... -D_XOPEN_SOURCE=... $LFS -Iinclude
  -O2 -g -Wall -Wextra -Wpedantic` (plus `-Werror` when `WERROR=1`).
- `_GNU_SOURCE` is never defined. No GNU `getopt_long`, no `<error.h>`, no `fts(3)`,
  no Linux-only filesystem calls, no `/proc`.

## Platform-specific code

The code keeps optional interfaces behind `#ifdef`/feature guards and has a POSIX
fallback:

| Area | File(s) | Guard / fallback |
| --- | --- | --- |
| `major()`/`minor()` for `ls -l` device files | `src/ls.c` | `<sys/sysmacros.h>` (POSIX XSH, present on Linux, BSDs, macOS). |
| Window size (`rows`/`cols`) | `src/stty.c` | `#ifdef TIOCGWINSZ` / `TIOCSWINSZ`; otherwise reports unsupported. |
| Optional termios flags | `src/stty.c` | `OLCUC`, `IMAXBEL`, `IUTF8`, `VEOL2`, `VRPRNT`, `VDISCARD`, high baud rates (`B57600`, `B115200`, `B230400`) are compiled only when defined. |
| High baud rates >38400 | `src/stty.c` | included only when the system defines their `B*` constants. |
| Alternate utmp file (`who file`) | `src/who.c` | `utmpxname()` is declared where glibc/Linux hides it under strict feature macros and used only on Linux/BSD/macOS; elsewhere `who file` reports "not supported". `ut_user`/`ut_line`/`ut_host` sizes use `sizeof` the struct fields, not `UT_*SIZE` macros. |
| Signal names/numbers | `lib/signals.c` | POSIX signal names with `#ifdef` for optional signals. |
| Terminal `S_ISVTX` etc. | `lib/mode.c` | Numeric `01000` instead of a platform macro where needed. |

All other code uses only ISO C17 and POSIX.1-2008/2024 interfaces (`getopt`,
`getline`, `stat`/`lstat`, `opendir`/`readdir`, `termios`, `utmpx`, `regex`,
`statvfs`, `clock_settime`, `sigaction`, `fork`/`exec`, `strcoll`, `setlocale`,
`regcomp`, ...).

## Assumptions avoided

- 64-bit `long`: offsets and sizes use `off_t`, `long long`, `unsigned long long`,
  `size_t`, `intmax_t`.
- Signed `char`: byte classification casts to `unsigned char`.
- Host byte order: checksums and output formatting use arithmetic, not type punning.
- Fixed-size path buffers: paths and lines are allocated dynamically (except small
  buffers in `who` for `/dev/<line>` sized 512 and the fixed `utmpx` fields).

## Verified environment

Only one environment has actually been built and tested so far:

- Fedora Linux (x86_64), gcc 16.2.1, glibc: `WERROR=1 sh ./build.sh` succeeds and
  `sh tests/run.sh` passes 106/106 assertions.
- `stty` was exercised on a pseudo-terminal via Python's `pty` module (`stty -a`,
  `stty -g` save/restore).

## Not yet verified

- Linux with musl (Alpine), 32-bit builds, FreeBSD, NetBSD, OpenBSD, macOS, illumos.
- Other compilers (clang was syntax-checked earlier only in the same Linux/glibc
  environment, not through the full suite).
- Large-file (>2 GiB) tests and big-endian systems.
- The CI workflow in `.github/workflows/ci.yml` encodes the intended matrix (Linux
  gcc, Linux clang, Alpine/musl container, 32-bit gcc-multilib, macOS, FreeBSD), but
  it has not been run in GitHub Actions yet.

Known likely porting risks: POSIX locale-dependent output widths in `ls`; `utmp`
field behaviour on BSD/macOS; `stty` flag sets and baud constants; minor header
differences under strict `_POSIX_C_SOURCE` on BSD libcs; `pr`/`od` formatting
differences. Expect small warning fixes on those systems.
