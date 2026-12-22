# `arch` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`arch`) and host `arch --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `arch [OPTION]...`
- Options and operands: `--help`, `--version`; no other options or operands.
- Behavior: print the machine hardware name from `uname(2)` and exit 0; reject operands and invalid options with status 1.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | `uname(2)` result; no locale-specific output |

## Variations and limits

See `docs/extra/arch.md`. This is a GNU profile command; FreeBSD base uses `uname -m`.
