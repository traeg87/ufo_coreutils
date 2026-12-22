# Spec sheet: `tac`

- White-room sources: GNU coreutils manual (`tac`) and host `tac --help` manual text. Own words only; no reference source or tests read.
- Synopsis: `tac [OPTION]... [FILE]...`
- Options and operands: `-b`/`--before` attach the separator before instead of after; `-r`/`--regex` interpret the separator as a regular expression; `-s STRING`/`--separator=STRING` set the separator instead of newline. `-` means standard input; no operand means standard input.
- Behavior: write each input file to standard output with its separator-delimited records in reverse order. Without `-b`, a separator belongs to the end of the record before it; with `-b`, it belongs to the start of the record after it, and a trailing separator is its own piece. Each file is processed separately. Default separator is newline. `--regex` uses the platform POSIX basic regular expression engine; an unmatched expression leaves the input unchanged.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors.
- Limits and portability: reads each input into dynamically allocated memory, so very large inputs use memory in proportion to size. No fixed path or line buffers. Regex behavior follows the platform `regex.h` implementation.

## Black-room checks

Compared against host GNU `tac` with `tests/extra-diff.sh`, including separator, before, and regex cases. Differences are recorded in `docs/extra/DIFFERENTIAL.md`.
