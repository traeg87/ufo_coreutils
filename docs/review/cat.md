# Review note: `cat`

Source: `src/cat.c` (61 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-u` is accepted (raw I/O is already unbuffered); unknown options exit 2.
- Reads use a 64 KiB buffer with `EINTR` retry; writes use `cu_write_all()`
  with partial-write handling and stop on error (status 1).
- `-` reads standard input; multiple operands are processed in order; open and
  close errors set status 1 and processing continues.

## Not verified

- Closed standard output and `/dev/full` are covered by the suites; files
  larger than the test size are not.
