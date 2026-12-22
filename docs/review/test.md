# Review note: `test`

Source: `src/test.c` (250 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `eval_unary`, `-t` | File descriptor operand larger than `INT_MAX` or negative | Treat as false (`isatty()` cannot succeed for it); no implementation-defined cast | Fixed: range check returns false; tests `test -t out of range fd`, `test -t negative fd` |

## Checked and accepted

- 0..4 argument special cases and the general recursive-descent parser follow
  the POSIX grammar, including `!`, `-a`, `-o`, and parentheses.
- Integer comparison operators use `strtoll()` with `errno` and end checks and
  report syntax errors as status 2.
- `=`/`!=` compare strings; unary file tests use `stat()`/`lstat()`/`access()`
  as required (`-h`/`-L` use `lstat()`, `-r`/`-w`/`-x` use `access()`).
- `[` requires the closing `]` and is the same binary.

## Open

- `==` is not accepted (GNU extension, not POSIX).

## Not verified

- ACL-dependent permission results for `-r`/`-w`/`-x`/`-O`/`-G`.
