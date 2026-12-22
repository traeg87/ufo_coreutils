# Review note: `tee`

Source: `src/tee.c` (95 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Output files are opened in order with `O_CREAT` and `O_TRUNC` or `O_APPEND`
  (`-a`); open failures are diagnosed, set status 1, and do not stop other
  outputs.
- Writes go through `cu_write_all()`; a failed output is closed and dropped
  while the remaining outputs and stdout keep receiving data.
- With no file operands, only standard output is written; `-i` ignores SIGINT.
- Read errors and close errors set status 1.

## Not verified

- Writing to a full device while other outputs succeed (covered for stdout by
  the `/dev/full` group); many hundreds of output files.
