# Review note: `csplit`

Source: `src/csplit.c` (344 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Input lines are read with `getline()` and streamed to output files. Only lines
  needed for lookahead (a pattern match and a negative offset) stay in memory;
  no fixed line limit.
- `-k` keeps completed files and the partial trailing range on an error.
- BRE compilation errors, missing delimiters, bad offsets, bad repeats, and
  zero line numbers are diagnosed before any output is written.
- Output names grow with the requested digit count; `-n` rejects values above
  `INT_MAX` and below 1; suffix exhaustion is diagnosed.
- Repeat operands are separate tokens (`{n}`, `{*}`, `{0}`); `{*}` stops
  cleanly at end of input or on a repeat with no further match.
- Partial output files are removed on error unless `-k` is given.
- Every write/close error sets status 1.

- Wildcard repeats (`{*}`) stop cleanly when no further match exists and end
  argument processing, matching GNU behavior.

## Open

- Very large `-n` values request a correspondingly large name buffer and
  produce huge names; POSIX sets no upper limit here.

## Not verified

- Non-UTF-8 locales for multibyte BREs; multi-GiB inputs with very large
  negative offsets (the offset-sized lookbehind stays in memory).
