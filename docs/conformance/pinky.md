# `pinky` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`pinky`) and host `pinky --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `pinky [OPTION]... [USER]...`
- Options and operands: short and long format options `-s`, `-l`, `-b`, `-h`, `-p`, `-f`, `-w`, `-i`, `-q`, and `--lookup`; user operands filter short output or select long users.
- Behavior: print short utmp login table or long account details for named users; long format requires a user; reject invalid options with status 1.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | utmp records and local time; `--lookup` accepted without DNS |

## Variations and limits

See `docs/extra/pinky.md`. Systemd-only seat records read by host GNU pinky are not merged.
