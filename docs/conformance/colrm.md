# `colrm` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base colrm(1) manual, POSIX shell conventions, and host `colrm --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `colrm [start [end]]`
- Operands: start, end (decimal positive integers). --help, --version.
- Behavior: Remove one or more columns from each line of standard input. Columns are numbered from 1. If end is omitted, remove from start to the end of the line.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/colrm.md |

## Variations and limits

See `docs/extra/colrm.md`. Matches host colrm for plain text. Tab expansion is approximate.
