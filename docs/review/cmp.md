# Review note: `cmp`

Source: `src/cmp.c` (97 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Comparison is streamed in 64 KiB chunks with separate buffers so short reads
  are handled; byte and line counters advance per compared byte.
- `-l` lists every differing byte as `byte oct1 oct2`; `-s` suppresses all
  output and the EOF message; default prints the first difference and stops.
- EOF messages go to standard error and set exit status 1; open and read
  errors return 2.
- Final stdout flush/error checked.

## Not verified

- Both operands being `-` (same non-seekable stream); files changing during
  comparison.
