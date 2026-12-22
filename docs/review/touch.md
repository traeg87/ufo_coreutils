# Review note: `touch`

Source: `src/touch.c` (268 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-t [[CC]YY]MMDDhhmm[.SS]` validates ranges, month lengths, and leap years;
  `-d` accepts the POSIX ISO 8601 form with optional fraction and `Z`.
- `-a` and `-m` use `UTIME_OMIT` for the other timestamp; `-r` copies both
  timestamps from the reference file.
- Missing files are created only when neither `-c` nor an error occurs;
  `-c` on a missing file succeeds silently.
- `utimensat()` failures produce diagnostics and status 1.

## Not verified

- Timestamps outside the range of `time_t`; symlink targets changed between
  `stat()` and `utimensat()`.
