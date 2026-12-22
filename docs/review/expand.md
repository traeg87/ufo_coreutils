# Review note: `expand`

Source: `src/expand.c` (123 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Tab lists are parsed with `strtoll()`, must be positive and strictly
  increasing, and are stored dynamically; multiple or single stops are
  distinguished.
- Tabs expand to the next stop (or one space past the last stop), backspaces
  step back, newlines reset the column.
- Multiple `-t` options: the last one wins (POSIX leaves this open).
- Read and write errors set status 1; final flush/error checked.

## Not verified

- Locale character widths; very large stop values produce correspondingly
  large output (no fixed cap, as POSIX allows).
