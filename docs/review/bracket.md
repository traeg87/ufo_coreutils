# Review note: `[`

Source: `src/test.c` (250 lines), installed as a second name for `test`.
Reviewed: 2026-12-21 with `test`.

## Findings

- Same code as `test` (see `docs/review/test.md`).
- The closing `]` operand is required; a missing `]` is diagnosed with status 2.
- Extra operands after `]` are treated as part of the expression, matching the
  POSIX rule that `]` must be the last argument.

## Checked and accepted

- `[` alias, `]` check, exit statuses 0/1/2.

## Not verified

- Same open items as `test`.
