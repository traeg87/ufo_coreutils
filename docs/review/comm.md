# Review note: `comm`

Source: `src/comm.c` (110 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Two inputs are read incrementally with `getline()` and compared with
  `strcoll()` in the current locale.
- `-1`, `-2`, and `-3` suppress the selected column; tabs align the remaining
  columns per the POSIX layout.
- Lines without a trailing newline get one added so columns stay aligned.
- File open and read errors set status 1; final flush/error checked.

## Not verified

- Unsorted input (POSIX behavior is unspecified); locales beyond C/C.UTF-8.
