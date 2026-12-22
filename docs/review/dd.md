# Review note: `dd`

Source: `src/dd.c` (400 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Block-size parsing rejects zero, negative, and `ERANGE`/trailing-junk
  operands; suffixes `b c k K m M w` are range checked against `ULLONG_MAX`.
- Sizes are checked against `SIZE_MAX` before allocation; `seek` is checked
  against `LLONG_MAX / obs` before `lseek()`.
- `conv=` combinations reject `lcase`+`ucase`, multiple code pages, and
  `block`+`unblock` or missing `cbs`.
- Reads and writes retry on `EINTR`; short reads produce partial record counts;
  `conv=noerror` continues after read errors.
- `conv=notrunc`, `nocreat`, `excl`, `sync`, `swab`, `block`/`unblock`, and the
  EBCDIC tables are covered by tests.
- Final output close errors change the status.

## Open

- `files=` is accepted and ignored (POSIX marks it XSI/optional in practice;
  not implemented). Recorded as a known omission in the note only.

## Not verified

- Signals during a long copy (partial block statistics); `RLIMIT_FSIZE` with
  `conv=sync`.
