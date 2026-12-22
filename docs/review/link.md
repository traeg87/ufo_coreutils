# Review note: `link`

Source: `src/link.c` (21 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Exactly two operands are required (after an optional `--`); the `link(2)`
  result is checked and errors exit 1.

## Not verified

- Permission and cross-device errors (kernel diagnoses).
