# Review note: `fold`

Source: `src/fold.c` (145 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-b` counts bytes, `-w` requires a positive width (rejected with status 2
  otherwise), and `-s` breaks at the last blank that fits.
- Tabs advance to the next 8-column stop, backspaces step back, carriage
  returns reset the column.
- Lines use `getline()`; write failures and read/ferror set status 1; final
  flush/error checked.

## Not verified

- Multibyte display widths (bytes count as one column); inputs without a final
  newline.
