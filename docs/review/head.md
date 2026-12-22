# Review note: `head`

Source: `src/head.c` (243 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-n`/`-c` accept plain, `+`, and `-` forms with `cu_parse_ll()` and reject
  negatives after the sign.
- Line mode uses `getline()`; `-n -N` keeps a ring of N lines whose capacity is
  clamped to `SIZE_MAX` (it grows only as lines arrive).
- Byte mode keeps the last N bytes in a growing buffer with overflow checks.
- Multiple files print `==> name <==` headers; read and write errors set
  status 1; final flush/error checked.

## Not verified

- Multi-gigabyte inputs; locale-independent because input is treated as bytes.
