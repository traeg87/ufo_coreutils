# Review note: `logname`

Source: `src/logname.c` (31 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Operands are rejected with status 2; `--` is accepted.
- The login name comes from `getlogin()`, with a fallback to
  `getpwuid(getuid())` when there is no controlling-terminal login (needed in
  test environments without a login record; documented as a variation).
- A missing name exits 1; write errors exit 1.

## Not verified

- Real terminal login sessions where `getlogin()` returns a name.
