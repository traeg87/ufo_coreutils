# `ptx` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`ptx`) and host `ptx --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `ptx [OPTION]... [INPUT]...`
- Options and operands: auto reference, flag truncation, ignore case, gap size, typeset mode, width, format flags, and input files or standard input.
- Behavior: split inputs into words and sentences, build permuted records with left and right context, sort by keyword, and print centered keyword lines with optional automatic references.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | POSIX `getopt` parsing |

## Variations and limits

See `docs/extra/ptx.md`. Narrow widths wrap at word boundaries into tail, before, key/after, and head fields, with truncation flags. `-O`, `-T`, `-r`, `-S`, `-W`, `-b`, `-i`, `-o`, `-R`, and traditional `-G` with an output file are implemented and covered by tests. One `-A` multi-word head edge at large widths is recorded in `docs/extra/DIFFERENTIAL.md`.
