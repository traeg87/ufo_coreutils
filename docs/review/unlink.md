# Review note: `unlink`

Source: `src/unlink.c` (21 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Exactly one operand is required (after an optional `--`); the `unlink(2)`
  result is checked and errors exit 1. Directories are refused by the kernel.

## Not verified

- Permission errors as a non-root user.
