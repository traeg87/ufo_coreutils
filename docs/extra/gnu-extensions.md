# Spec sheet: GNU command-line extensions

- White-room sources: GNU coreutils manuals for `date`, `sort`, `uniq`, `split`, `cp`, and `ls`, plus host `--help` text. No reference source or tests were read.
- Profile: GNU profile default; BSD profile keeps its own behavior. Shared option permutation is off when `POSIXLY_CORRECT` is set.
- Shared option permutation: options after operands are moved before operands by `lib/longopts.c`. A `--` token keeps later tokens as operands. Tokens that look like negative numbers are kept as operands when the short-option string has no matching digit option.
- `date -d DATE`: parses `@seconds`, `now`, `today`, `yesterday`, `tomorrow`, ISO `YYYY-MM-DD[ HH:MM[:SS]]`, `T` separator, `Z`/`UTC`/`GMT` suffix, and `Mon DD [YYYY]` dates. Formats output with the usual `date` format operand.
- `sort -V`: compares version strings. Numeric runs compare by value; leading zeros and `~` follow common version ordering. Works with sort keys and `-r`.
- `uniq -i`, `-D`, `--all-repeated[=METHOD]`: `-i` folds case for comparison. `-D` prints every line in repeated groups. `METHOD` is `none`, `prepend`, or `separate`; `-D -c` fails.
- `split -n SPEC`: accepts `N`, `K/N`, `l/N`, and `r/N`. Numeric splits balance bytes with earlier chunks getting the extra byte. `K/N` writes chunk K to standard output. `l/N` splits contiguous lines; `r/N` distributes lines round-robin.
- `cp --parents`: copies source path components under the destination directory and creates missing parent directories. Leading `/` and `./` are stripped. The destination must be a directory.
- `ls --color[=WHEN]`: `WHEN` accepts `always`/`yes`/`force`, `auto`/`tty`/`if-tty`, and `never`/`no`/`none`. Reads `LS_COLORS`; unset `LS_COLORS` uses built-in type colors. Colors file types, modes, links, and extension patterns. `--color` without an argument means `always`.

## Limits

`date -d` covers common formats, not all free-form or relative GNU date strings. `ls --color` uses simplified built-in defaults and does not fully match every terminal or SELinux detail. `split -n` buffers input in memory.

## Black-room checks

`tests/dropin.sh` and `tests/extra-diff.sh` cover these extensions against host GNU tools. See `docs/extra/DIFFERENTIAL.md` for triage notes.
