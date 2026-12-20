# `who` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/who.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `who [-abdHlmpqrsTtu] [file]`
- Options: All POSIX record-selection options; -v accepted as a no-op.
- Operands and behavior: Reads the utmpx database; alternate files use utmpxname where available; idle time comes from /dev/<line> access time. -T shows writable state.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | who status, who -q, who -b |
| Standard output format | Implemented; smoke-tested | who status, who -q, who -b |
| Exit statuses | Implemented; smoke-tested | who status, who -q, who -b |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

- On systems with `<utmpx.h>` (Linux, macOS, FreeBSD, NetBSD), entries come from
  `getutxent()` and the full record-type options work.
- On systems without `<utmpx.h>` (OpenBSD), configure sets `CU_HAVE_UTMPX=0` and
  `who` reads `<utmp.h>` `struct utmp` records directly. Only `ut_line`, `ut_name`,
  `ut_host` and `ut_time` exist there, so record-type options (`-b`, `-d`, `-l`,
  `-p`, `-r`, `-t` and the type-specific part of `-a`) cannot classify records and
  print none; `-H`, `-q`, `-m`, `-T`, `-u` and an alternate file work.
- Idle time and terminal state are derived from `/dev/<line>` as on other systems.
- POSIX-permitted choices are noted in DECISIONS.md.
