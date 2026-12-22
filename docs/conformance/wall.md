# `wall` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base wall(1) manual, POSIX shell conventions, and host `wall --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `wall [-n] [-g group] [-t timeout] [file | message]`
- Options: -n, -g group, -t timeout, --help, --version.
- Behavior: Write a broadcast message to logged-in users. Options: -n no banner, -g group filter, -t timeout.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/wall.md |

## Variations and limits

See `docs/extra/wall.md`. Reads the message from a file or operand or standard input and writes to /dev terminals found in utmp. Group filtering and timeout are accepted without full effect.
