# `hexdump` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base hexdump(1) manual, POSIX shell conventions, and host `hexdump --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `hexdump [-bCcdooxX] [-s off] [-n len] [-v] [file]`
- Options: -b -C -c -d -n -o -s -v -x -X, --help, --version.
- Behavior: Display bytes in several formats. Options: -C canonical, -b octal bytes, -c characters, -d decimal words, -o octal words, -x hex words, -X hex bytes, -s skip, -n length, -v no squeezing.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/hexdump.md |

## Variations and limits

See `docs/extra/hexdump.md`. Matches host hexdump for canonical, byte and word formats on partial and full lines. Custom `-e` format strings and `-f` format files cover common address, byte, word, character, named-character, and printable units.
