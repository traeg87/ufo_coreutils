# Review note: `who`

Source: `src/who.c` (374 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass. An alternate file that cannot be read exits 0
with no output, which matches host GNU `who` (checked with
`who /nonexistent_utmp`). POSIX leaves the diagnostic wording open.

## Checked and accepted

- utmp/utmpx fields are copied up to the first NUL or field size, so fields
  without a terminator are safe.
- Record-type selection (`-b -d -l -p -r -t -u -a`) follows the utmpx type
  constants; `-s` and `-v` are accepted; `-q` prints the user list and count;
  `-m` matches the controlling terminal or prints nothing; `-H` prints a
  header; `-T` probes `/dev/<line>` writability.
- Idle time comes from `/dev/<line>` access time with bounded formatting.
- OpenBSD fallback reads `<utmp.h>` records directly (documented limits).
- Final flush/error checked.

## Open

- Records printed for `-b`, `-l`, `-p`, `-r`, `-t` use implementation-chosen
  names and line values (POSIX leaves the text open except the type).

## Not verified

- A live system utmp file was compared during the earlier conformance pass;
  this review re-read the code only.
