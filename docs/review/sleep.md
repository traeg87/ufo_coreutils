# Review note: `sleep`

Source: `src/sleep.c` (51 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Each operand is parsed with `strtold()`, rejects negative, NaN, infinite,
  and values over 1e15, and supports fractions; multiple operands are summed
  into a `timespec`.
- `nanosleep()` is restarted on `EINTR` with the remaining time; other errors
  diagnose and exit 1.
- `--` is accepted; missing operands and invalid values are errors.

## Sum of operands

- A sum above 9e18 seconds is rejected with `time interval overflow` and
  status 1 before the `time_t` cast. Test: `sleep sum overflow`.

## Not verified

- Signal interruption behavior (remaining time is passed back by
  `nanosleep()` but the utility continues sleeping, per POSIX).
