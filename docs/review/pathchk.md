# Review note: `pathchk`

Source: `src/pathchk.c` (90 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-p` enforces a 255-character limit, 14-character components, and portable
  characters (`A-Z a-z 0-9 . _ -`); `/` resets the component length.
- Native mode uses `pathconf("/", _PC_NAME_MAX)` and `_PC_PATH_MAX` with
  `NAME_MAX` fallback and skips limits the system reports as unlimited.
- Empty pathnames are rejected; errors set status 1, usage errors 2.

## Not verified

- Filesystems where `pathconf` differs per mounted directory; non-ASCII
  portable name rules (POSIX leaves these implementation-defined).
