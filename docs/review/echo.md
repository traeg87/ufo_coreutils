# Review note: `echo`

Source: `src/echo.c` (78 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-n` is recognized only as the first operand (and only when it is exactly
  `-n`); other leading `-` arguments are printed literally.
- XSI escapes are interpreted: `\a \b \c \f \n \r \t \v \\` and `\0nnn`;
  `\c` stops all output including the trailing newline.
- Unknown escapes are written as backslash plus the character; a trailing
  backslash is written literally.
- Write errors set status 1 and the final flush/error is checked.

## Not verified

- Binary bytes in arguments (NUL cannot appear in argv).
