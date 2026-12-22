# `base32` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`base32`), host `base32 --help` text, and RFC 4648. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `base32 [OPTION]... [FILE]`
- Options and operands: `-d`, `-i`, `-w COLS` and their long forms; one optional FILE; `-` means standard input.
- Behavior: RFC 4648 base32 encode with line wrapping and `=` padding; decode ignores newlines, accepts missing padding, validates padding and trailing bits, ignores other non-alphabet bytes only with `-i`; invalid input returns status 1.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | Byte-based RFC 4648 encoding; locale-independent |

## Variations and limits

See `docs/extra/base32.md`. Output is streamed; partial output on some malformed inputs with `-i` can differ from GNU `base32`.
