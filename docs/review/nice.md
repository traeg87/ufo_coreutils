# Review note: `nice`

Source: `src/nice.c` (44 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-n increment` is parsed with `cu_parse_ll()` and clamped to `INT_MIN`..
  `INT_MAX`; the default increment is 10.
- The utility is invoked with `execvp()`; missing utilities return 127 and
  other exec errors 126.
- A failed `nice()` call is ignored and the utility still runs, as POSIX
  allows.

## Not verified

- Permission-denied negative increments as a non-root user; whether host
  behavior warns on failure (diagnostic wording is unspecified).
