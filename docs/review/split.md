# Review note: `split`

Source: `src/split.c` (226 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-b`/`-l` reject zero, negative, `ERANGE`, and trailing junk; `k`/`m`
  suffixes multiply with overflow checks; `-b` and `-l` together are rejected.
- `-a` accepts 1..`INT_MAX`; suffix exhaustion is diagnosed with status 1.
- Output is buffered in a 64 KiB static buffer flushed with partial-write and
  `EINTR` handling; the final close error changes the status.
- Lines are read with `getline()` (no line length limit).
- Input errors and open errors are diagnosed; `-` input works.

## Open

- Suffix generation only uses lowercase letters (POSIX default alphabet).

## Not verified

- Very large `-b` values on 32-bit `size_t`; full disk during split.
