# Review note: `timeout`

Source: `src/timeout.c` (233 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Durations use `strtold()` with `s m h d` suffixes, reject negative, NaN, and
  values over 1e15, and convert to `timespec`; `-s` resolves signal names and
  numbers; invalid values exit 2.
- The child is placed in its own process group (unless `-f`) and signals are
  sent to the group; a best-effort `setpgid()` closes the fork race.
- SIGINT/SIGTERM/SIGHUP/SIGQUIT handlers set a flag; the wait loop forwards
  those signals to the child and restarts its `-k` timer.
- On timeout the exit status is 124 unless `-p` is given; a child killed by a
  signal makes `timeout` re-raise that signal with core dumps disabled.
- `execvp()` failures return 127/126; `fork()`/`waitpid()` failures return 125.

## Not verified

- Signals arriving between `fork()` and installing handlers; platforms without
  process groups for the child; `-k` expiry racing with child exit.
