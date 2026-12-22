# `shuf` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`shuf`) and host `shuf --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `shuf [OPTION]... [FILE]`, `shuf -e [OPTION]... [ARG]...`, or `shuf -i LO-HI [OPTION]...`
- Options and operands: `-e`/`--echo`, `-i`/`--input-range`, `-n`/`--head-count`, `-o`/`--output`, `--random-source`, `-r`/`--repeat`, `-z`/`--zero-terminated`; one optional FILE or `-`.
- Behavior: emit a random permutation, deterministic with a zero-filled random source for common cases; support limited head count, repeat mode, NUL delimiter, and output file. Reject bad ranges, bad counts, conflicting `-e` and `-i`, and bad operands with status 1.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | Byte-based lines and delimiters; locale-independent |

## Variations and limits

See `docs/extra/shuf.md`. Random permutations differ from GNU for general random sources. Options after operands depend on the shared option parser.
