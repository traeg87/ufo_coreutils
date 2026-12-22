# Review note: `pwd`

Source: `src/pwd.c` (84 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-L` (default) validates `$PWD`: absolute, no `.`/`..` components, and the
  same `(dev, ino)` as `.`; otherwise it falls back to `getcwd()`.
- `-P` always uses `getcwd()`.
- `getcwd()` grows the buffer on `ERANGE` with an overflow guard.
- Operands are rejected with status 2; write errors exit 1.

## Not verified

- Deleted working directory (diagnostic from `getcwd`, status 1); very long
  paths beyond the growth guard.
