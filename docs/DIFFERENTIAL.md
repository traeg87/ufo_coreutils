# Differential test triage

`tests/differential.sh` runs our binary and the host reference binary on the same
fixed inputs and compares stdout bytes and exit status (and resulting files for
file operations). It never compares diagnostic wording. The script skips a case
when the host reference tool is missing.

## Local run (2026-12-20)

- Platform: Fedora Linux x86_64, glibc, gcc 16.2.1.
- Reference: GNU coreutils 9.10 (host `/usr/bin/*`).
- Result: **129 passed, 0 failed, 0 skipped**.
- Locale/timezone: `LC_ALL=C`, `TZ=UTC0` for both sides.

CI runs the script on Linux (gcc, clang, 32-bit, arm64, sanitizers), macOS,
FreeBSD, NetBSD and OpenBSD. It is not run on Alpine/musl (BusyBox host tools)
or the qemu s390x job (where `uname -m` reports the emulated target). All of those
CI jobs pass with the triage skips listed below.

## Covered cases

- Text/stream: `cat`, `wc`, `head`, `tail`, `cut`, `paste`, `tr`, `fold`,
  `expand`, `unexpand`, `comm`, `join`, `uniq`, `sort`, `split`, `dd`, `od`,
  `cksum`, `cmp`, `printf`.
- Parsing/expressions: `expr`, `test`, `true`, `false`, `env`.
- Paths/time/system: `basename`, `dirname`, `date` timezone fields, `uname`,
  `id`, `tty` non-terminal case, `readlink`, `realpath`, `ls` simple formats,
  `du -sk`.
- File effects: `cp -p` content and mode, `mv`, `ln` hard and symbolic, `mkdir -p`,
  `rmdir`, `rm -rf`, `chmod` numeric and symbolic, `touch -c`, `split -l`.

## Triage list: known differences not compared

| Area | Difference | Classification |
| --- | --- | --- |
| Whitespace padding | GNU coreutils 9.7+ pads `wc` counts to a fixed width on stdin; BSD tools pad counts differently. | `wc` and `uniq -c` comparisons collapse blank runs; POSIX permits blank padding. |
| `od` output layout | BSD/macOS `od` differs from GNU `od` in offsets, spacing, and `-a` names. | `od` cases run only when host `od` is GNU; own tests cover `od` on all platforms. |
| `head -n 0` / `head -n -2` | BSD/macOS `head` rejects zero and negative counts; ours accepts them (GNU-compatible, tested in `tests/run.sh`). | Differential skips a form when the host rejects it. |
| `expr substr` | BSD/macOS `expr` rejects `substr`; ours implements it and `tests/run.sh` checks it. | Differential skips when the host rejects it. |
| `echo` backslash escapes | Our `echo` interprets XSI escapes (`\t`, `\c`, etc.); GNU `/bin/echo` default does not. | POSIX XSI choice; documented in `DECISIONS.md`. Plain text output matches and is covered indirectly. |
| `od -a` bytes >= 0x80 | Our `-a` prints octal for bytes above ASCII; GNU prints names such as `del`. | POSIX leaves the exact character names/formatting implementation-defined; documented in `DECISIONS.md`. |
| `od -f` | Our float columns use our own spacing/precision format. | POSIX allows implementation formatting details; documented in `DECISIONS.md`. |
| `od` legacy operand | XSI `[+]offset[.][b]` is implemented; it is compared with GNU where supported. | XSI form, not required on all host tools. Skipped only if host rejects it (CI result noted in `CONFORMANCE.md`). |
| `dd` statistics | Record counts, byte counts and speed text are on stderr and differ. | POSIX does not fix the statistics text; only stdout/file effects are compared. |
| `timeout -s KILL` | On timeout our status is 124 per POSIX; GNU returns 137 for a signal-terminated child without `-p`. | POSIX-required exit status; documented in `DECISIONS.md`. |
| `ls -l` long format | Total-line units, date strings, and locale widths differ by system. | Only `-1`, `-a`, `-d`, `-F`, `-m` are compared. Long format is covered by our own tests and checklist. |
| NetBSD `fold -s` | NetBSD fold drops the blank at the fold point; ours and GNU/FreeBSD keep all input bytes (e.g. `  hi there` at width 4). | `fold -s` differential case is skipped on NetBSD and OpenBSD; the own test and other hosts still check it. |
| NetBSD `sort -n -k` | NetBSD does not apply global `-n` to a `-k` key the same way; POSIX key-local numeric modifier `-k2,2n` is compared instead. | Differential uses `-k2,2n`; own tests cover `-n` combinations. |
| `sort` collation | Non-C locales delegate to libc; host and ours can order differently under some locales. | Differential runs use `LC_ALL=C`; locale behavior is delegated to libc per `PLAN.md`. |
| `date` current time / setting | Reading the clock is time-dependent; setting the clock needs privilege. | Only deterministic `TZ` offset fields are compared; clock setting is not tested. |
| `who`, `df`, `stty`, pty output | Depends on system utmp/disk/terminal state. | Covered by smoke assertions, pty helper in `tests/run.sh`, and checklists; not compared with host output. |
| GNU extensions | Some GNU extensions and long options are implemented; remaining gaps and accepted differences are listed in `docs/extra/DIFFERENTIAL.md` and `EXTENSIONS.md`. | Documented per feature; compare only the covered cases. |
| Diagnostics | Error message text and wording differ. | POSIX leaves wording unspecified; only exit status is compared. |
| Cross-arch emulation | Under qemu-user, `uname -m` reports the emulated target (`s390x`) while the host reference reports the host (`x86_64`). | Environment-dependent; the s390x CI job does not run the differential script. |

No unexplained discrepancy was found in the 129 locally compared cases.
