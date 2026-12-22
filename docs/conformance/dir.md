# `dir` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`dir`, `ls`) and host `dir --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `dir [OPTION]... [FILE]...`
- Options and operands: shared `ls` options; default format is vertical columns (`-C`); explicit format options override the default.
- Behavior: list files and directories through the shared `ls` implementation, with column layout by default; GNU meaning is used where options conflict.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | Shared `ls` locale and column-width handling |

## Variations and limits

See `docs/extra/dir.md`. Long-format and locale layout details follow the shared `ls` notes.
