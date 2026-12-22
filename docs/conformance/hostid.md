# `hostid` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`hostid`) and host `hostid --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `hostid [OPTION]...`
- Options and operands: `--help`, `--version`; no short options; no operands.
- Behavior: print eight lowercase hexadecimal digits from `gethostid(3)` and a newline; reject operands and invalid options with status 1.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | `gethostid(3)` value; locale-independent |

## Variations and limits

See `docs/extra/hostid.md`. The value depends on the host configuration.
