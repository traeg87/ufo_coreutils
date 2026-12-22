# `colcrt` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base colcrt(1) manual, POSIX shell conventions, and host `colcrt --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `colcrt [-] [-2] [file ...]`
- Options: -, -2, --help, --version.
- Behavior: Strip underlining and overstrikes from nroff output. Options: - suppress underlining, -2 print all half-lines.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/colcrt.md |

## Variations and limits

See `docs/extra/colcrt.md`. Handles backspace, overstrike, underscore underlining, `-`, and `-2` half-line spacing.
