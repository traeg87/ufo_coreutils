# Review note: `uname`

Source: `src/uname.c` (54 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-a` selects all fields; individual `-s -n -r -v -m` flags select fields in
  the POSIX order; the default is `-s`.
- Operands are rejected with status 2; `uname()` failure exits 1; output
  spacing and final flush/error are checked.

## Not verified

- Platforms where some `utsname` fields are empty or fixed strings (output is
  still spaced correctly).
