# Review note: `rmdir`

Source: `src/rmdir.c` (61 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-p` removes trailing slashes, then each parent up to, but not including,
  `/`.
- Missing operands are a usage error (status 2); non-empty and missing
  directories report errors and set status 1.
- Paths are copied into heap memory; no fixed path buffer.

## Not verified

- Paths ending in `.` or `..` (kernel diagnoses); permission failures as a
  non-root user.
