# Review note: `env`

Source: `src/env.c` (69 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-i` (and the historical `-`) clears the environment before assignments are
  applied; `--` ends options; unknown options report an error with status 125.
- `name=value` operands are validated (non-empty name, `setenv()` errors) and
  applied in order before the utility is located.
- Without a utility operand, the current environment is printed one
  `name=value` per line; final flush/error checked.
- `execvp()` failures diagnose the utility and return 127 for `ENOENT` and 126
  for other errors.

## Not verified

- Environment values containing newlines in listing mode; very large
  environments.
