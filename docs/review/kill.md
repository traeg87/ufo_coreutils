# Review note: `kill`

Source: `src/kill.c` (113 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-l` with no argument lists known signal names; with an exit status it
  accepts 0..255, maps values above 128 by subtracting 128, and prints the
  name (or `0` for zero).
- `-s signal_name`, `-SIGNAL`, `--`, and a default SIGTERM are handled; signal
  names accept digits, names, and a `SIG` prefix.
- PIDs are parsed with `cu_parse_ll()` and range checked against
  `INT_MIN..INT_MAX`; each `kill()` failure is diagnosed and sets status 1
  while other PIDs are still attempted.
- Signal names come from the guarded table in `lib/signals.c`.

## Not verified

- Sending signals to processes owned by other users; real-time signals
  (not in POSIX `kill -l` output).
