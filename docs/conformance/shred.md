# `shred` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`shred`) and host `shred --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `shred [OPTION]... FILE...`
- Options and operands: `-f`, `-n N`, `--random-source=FILE`, `-s N`, `-u`, `-v`, `-x`, `-z`; one or more files or `-`.
- Behavior: overwrite regular files for N random passes, round regular file size up to block size unless exact or `-s`, add zero pass with `-z`, remove with `-u`, and support forced permission changes.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | File-effect checks in tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | Byte-based overwrite; locale-independent |

## Variations and limits

See `docs/extra/shred.md`. `--remove=HOW` optional values are not implemented.
