# `col` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base col(1) manual, POSIX shell conventions, and host `col --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `col [-bfphx] [-l num]`
- Options: -b, -f, -p, -h, -x, -l num, --help, --version.
- Behavior: Filter reverse line feeds and control characters. Options: -b no backspaces, -f permit forward half-line feeds, -p pass unknown controls, -h convert spaces to tabs, -x convert tabs to spaces, -l lines buffer size.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/col.md |

## Variations and limits

See `docs/extra/col.md`. Handles overstrike cells, carriage return, backspace, escape sequences, tabs, `-b`, `-h`, `-x`, and `-p`. Half-line feed and full reverse-line-feed buffering are not complete.
