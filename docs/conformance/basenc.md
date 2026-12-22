# `basenc` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`basenc`), host `basenc --help` text, RFC 4648, and the Z85 specification. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `basenc [OPTION]... [FILE]`
- Options and operands: base64, base64url, base58, base32, base32hex, base16, base2msbf, base2lsbf, and z85 selectors; `-d`, `-i`, `-w COLS`; one optional FILE.
- Behavior: encode and decode all listed alphabets; wrapping default 76; decode validates padding and unused bits; invalid input and bad options return status 1.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | Byte-based alphabets; locale-independent |

## Variations and limits

See `docs/extra/basenc.md`. Input is read into memory before conversion.
