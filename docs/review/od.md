# Review note: `od`

Source: `src/od.c` (451 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Type strings are parsed with overflow checks; only POSIX sizes are accepted
  (`a`/`c` 1, `f` 4/8, integers 1/2/4/8) and default sizes are applied.
- `-j`/`-N`/legacy offsets use `strtoull()` with overflow checks; an offset
  past end of input is an error.
- Output blocks are read across multiple files; addresses start at the skip
  value and continue across files.
- Duplicate-line suppression is disabled by `-v`.
- Data is copied with `memcpy()` from byte buffers, so alignment and byte order
  are safe on big-endian and 32-bit targets.
- Final flush/error checked.

## Open

- Address field width is fixed (6 hex, 7 octal/decimal) and expands with
  `printf` for very large offsets.

## Not verified

- Float output formatting against every POSIX-permitted layout; non-seekable
  inputs larger than the block size.
