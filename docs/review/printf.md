# Review note: `printf`

Source: `src/printf.c` (565 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `emit_char` | `%c` with an empty string argument or a missing argument | Write one NUL byte (the first character is the end-of-string; matches host GNU `printf`) | Fixed: `emit_char` always writes one byte; test `printf %c empty NUL` |

## Checked and accepted

- Format parsing handles flags `-+ #0`, width and precision including `*`
  with negative values, `hjlztL` modifiers, and conversions
  `diouxXfFeEgGcsb` and `%%`.
- Integer conversion uses `unsigned long long` magnitude so `LLONG_MIN` is
  handled; precision, `#`, and zero padding follow C rules.
- Float conversion caps the precision passed to `snprintf()` at the largest
  nonzero decimal digit count for a binary `long double` and streams zero
  padding, including exponent placement for `e`/`g` and `#`.
- `%b` supports escapes, `\c` stops output, and `\0nnn` takes up to three
  digits after the zero.
- Numeric arguments use `strtoll`/`strtoull`/`strtold` with base detection and
  character constants; invalid numbers report status 1 and use 0.
- The format repeats while arguments remain; huge widths stream in 64 KiB
  chunks; final flush/error checked.

## Not verified

- Exact float formatting against GNU for every precision and flag combination
  (the review plan's large-precision checks were done earlier).
