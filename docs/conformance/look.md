# `look` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base look(1) manual, POSIX shell conventions, and host `look --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `look [-adf] [-t term] string [file ...]`
- Options: -a, -d, -f, -t char, --help, --version.
- Behavior: Print lines from a sorted file that begin with a string. Options: -a use alternate dictionary, -d compare only letters, digits and blanks, -f ignore case, -t terminator.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/look.md |

## Variations and limits

See `docs/extra/look.md`. Uses a linear scan over sorted input instead of binary search. `-t` is accepted; the search key is not cut at the terminator. Default file is /usr/share/dict/words.
