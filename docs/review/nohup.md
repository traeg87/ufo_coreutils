# Review note: `nohup`

Source: `src/nohup.c` (66 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- SIGHUP is set to `SIG_IGN` before the utility runs.
- A terminal stdin is redirected from `/dev/null`; a terminal stdout is
  redirected to `nohup.out`, then `$HOME/nohup.out` when the current directory
  is not writable; a terminal stderr is redirected to the current stdout.
- Redirect failures diagnose and exit 1; `execvp()` failures return 127/126.
- The `$HOME` path buffer is sized from the string length.

## Not verified

- Real terminal runs are covered by the pty checks in `tests/run.sh`; ACL or
  read-only `$HOME` error paths are not.
