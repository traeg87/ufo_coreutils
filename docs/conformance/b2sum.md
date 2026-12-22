# `b2sum` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`b2sum`), host `b2sum --help` text, and RFC 7693. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `b2sum [OPTION]... [FILE]...`
- Options and operands: `-b`, `-c`, `-l BITS`, `--tag`, `-t`, `-z`, `--ignore-missing`, `--quiet`, `--status`, `--strict`, `--warn`; files or standard input.
- Behavior: stream BLAKE2b digest with selectable bit length; normal, binary, tag, and NUL output; check mode parses normal and tag lines, prints OK/FAILED, and respects quiet/status/ignore-missing/strict/warn.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | Byte-based hashing; locale-independent |

## Variations and limits

See `docs/extra/b2sum.md`. Unusual filename escaping is not implemented.
