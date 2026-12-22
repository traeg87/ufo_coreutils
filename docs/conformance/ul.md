# `ul` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base ul(1) manual, POSIX shell conventions, and host `ul --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `ul [-i] [-t terminal] [file ...]`
- Options: -i, -t terminal, -T terminal, --help, --version.
- Behavior: Filter nroff underlining sequences. Options: -i indicate underlining on separate line, -t/-T terminal, --help, --version.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/ul.md |

## Variations and limits

See `docs/extra/ul.md`. Basic backspace underscore/overstrike removal. Terminal capability selection and separate underline lines are not complete.
