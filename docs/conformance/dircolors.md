# `dircolors` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`dircolors`), host `dircolors --help` text, and the public default database output. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `dircolors [OPTION]... [FILE]`
- Options and operands: Bourne and C shell output, print database, print LS colors, and one database FILE; no FILE uses the built-in database.
- Behavior: parse keywords, extensions, comments, and `TERM`/`COLORTERM` filters; emit `LS_COLORS` assignment and export for the selected shell.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented; tested | `TERM`, `COLORTERM`, and `SHELL` handling |

## Variations and limits

See `docs/extra/dircolors.md`. Diagnostics are not byte-compared. `--print-ls-colors` prints key/value pairs.
