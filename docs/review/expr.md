# Review note: `expr`

Source: `src/expr.c` (390 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Arithmetic uses `intmax_t` with overflow checks for `+`, `-`, `*`, division
  by zero, and `INTMAX_MIN / -1`.
- Grammar precedence (`|`, `&`, comparisons, `+ -`, `* / %`, `:`) and
  keyword operands `length`, `substr`, `index`, `match` follow the POSIX
  grammar.
- `substr` validates position and length and returns the empty string for
  out-of-range positions; `index` returns 0 for no match or empty second
  operand.
- Regular expressions are anchored to the start; an invalid BRE is diagnosed
  and status 2 is returned.
- Exit statuses 0/1/2 follow the truth value and error rules; write errors
  return 2.

## Not verified

- Locale collation and multibyte behaviour of `length`/`index`/`substr`
  beyond C/C.UTF-8.
