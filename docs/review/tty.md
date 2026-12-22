# Review note: `tty`

Source: `src/tty.c` (40 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-s` suppresses output and only sets the status; operands are rejected with
  status 2.
- Non-terminal input prints `not a tty` (unless `-s`) and exits 1; a terminal
  prints the name from `ttyname()` and exits 0.
- Write errors are checked when output is produced.

## Not verified

- Pseudo-terminal checks are covered by `tests/run.sh` when `python3` exists.
