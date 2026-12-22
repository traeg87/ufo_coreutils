# Review note: `unexpand`

Source: `src/unexpand.c` (167 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Tab lists use the same strict parser as `expand`; `-t` implies `-a`.
- Without `-a`, only leading blanks (after a newline or after the last
  non-blank) are converted; with `-a`, every blank run is converted.
- Runs are gathered across spaces and tabs, then tabs are emitted only where a
  stop is reached within the run; otherwise spaces are emitted.
- Read and write errors set status 1; final flush/error checked.

## Not verified

- Locale character widths; mixed backspace/carriage-return input in `-a`
  mode beyond the basic rules.
