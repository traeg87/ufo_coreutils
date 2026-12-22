# Review note: `sync`

Source: `src/sync.c` (11 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Calls `sync()` and exits 0. Extra operands are ignored; the GNU `sync FILE`
  extension is intentionally not implemented.

## Not verified

- No failure path exists in the POSIX interface.
