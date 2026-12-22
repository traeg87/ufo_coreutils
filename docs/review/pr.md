# Review note: `pr`

Source: `src/pr.c` (423 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Lines are read with `getline()` and expanded/compressed into a dynamic
  buffer with overflow-checked growth.
- Numeric options (`-l`, `-o`, `-w`, `-n`, `-e`, `-i`, `-columns`, `+page`) are
  range checked and rejected when invalid; zero page length and width are
  rejected (matches host GNU behavior for `-l 0`).
- `-l`/`-w` spread over separate operands and attached options are accepted.
- `-r` turns open errors into warnings, otherwise the status is 1.
- Final stdout flush/error is checked.

## Open

- Multiple input files are concatenated into one stream and the header is the
  first file name.

## Not verified

- Header/footer layout differences against the POSIX page for exotic
  page-length/offset combinations; locale-dependent date header.
