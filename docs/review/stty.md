# Review note: `stty`

Source: `src/stty.c` (457 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `main`, option parsing | Both `-a` and `-g` given | Diagnose the mutually exclusive combination | Fixed: exits 1 with a diagnostic; test `stty -a -g rejected` |

## Checked and accepted

- `-g` output round-trips through this `stty` (separate and grouped operands).
- Numeric `min`, `time`, `speed`, `rows`, `cols` values are parsed with
  `strtol()` and range checked; control characters must be a single byte or a
  `^X` form.
- All output goes through `stdout`; `stdout` flush/error checked at the end.
- `tcgetattr`/`tcsetattr` failures produce status 1.
- Optional platform symbols (`V*`, `B*`, `TIOCSWINSZ`) are guarded.

## Open

- The `-g` token format is implementation-specific (documented in
  `docs/DECISIONS.md`).

## Not verified

- Real serial devices and every termios flag combination; only a pty was used.
