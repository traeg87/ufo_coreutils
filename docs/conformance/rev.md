# `rev` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base rev(1) manual, POSIX shell conventions, and host `rev --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `rev [-0] [file ...]`
- Options: -0/--zero use NUL separator, --help, --version.
- Behavior: Reverse the characters of each input line. With -0, use NUL as the line separator.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/rev.md |

## Variations and limits

See `docs/extra/rev.md`. Matches host rev for normal and NUL-separated input. Reverse characters as bytes; multibyte grapheme clusters are not reordered as UTF-8 characters.
