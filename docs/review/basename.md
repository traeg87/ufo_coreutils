# Review note: `basename`

Source: `src/basename.c` (53 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Trailing slashes are removed; all-slash input yields `/`; empty input yields
  an empty line.
- The suffix is stripped only when it is shorter than the result and matches
  the end.
- Exactly one or two operands (after `--`) are accepted; output write errors
  set status 1.

## Not verified

- Inputs longer than `SIZE_MAX` are not possible; multibyte names are copied
  byte for byte.
