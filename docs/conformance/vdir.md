# `vdir` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`vdir`, `ls`) and host `vdir --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `vdir [OPTION]... [FILE]...`
- Options and operands: shared `ls` options; default format is long (`-l`); explicit format options override the default.
- Behavior: list files and directories through the shared `ls` implementation, with long format by default; GNU meaning is used where options conflict.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | Shared `ls` locale and column-width handling |

## Variations and limits

See `docs/extra/vdir.md`. Long-format and locale layout details follow the shared `ls` notes.
