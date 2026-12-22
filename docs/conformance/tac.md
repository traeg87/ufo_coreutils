# `tac` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`tac`) and host `tac --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `tac [OPTION]... [FILE]...`
- Options and operands: `-b`, `-r`, `-s STRING`, and their long forms; `-` means standard input; no operand means standard input.
- Behavior: reverse separator-delimited records for each file; default separator is newline; `-b` attaches separators before records; `-r` uses POSIX basic regular expressions via `regcomp`/`regexec`; unmatched regex leaves input unchanged.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | POSIX regex engine; default separator is locale-independent |

## Variations and limits

See `docs/extra/tac.md`. The whole input is held in dynamic memory, unlike GNU `tac` temporary-file buffering for non-seekable input. Regex syntax follows the platform POSIX engine.
