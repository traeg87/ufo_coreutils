# Spec sheet: `shuf`

- White-room sources: GNU coreutils manual (`shuf`) and host `shuf --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base with a smaller option set.
- Synopsis: `shuf [OPTION]... [FILE]`, `shuf -e [OPTION]... [ARG]...`, or `shuf -i LO-HI [OPTION]...`
- Options and operands: `-e`/`--echo` use arguments as input lines; `-i`/`--input-range=LO-HI` use decimal numbers LO through HI; `-n`/`--head-count=COUNT` limit output lines; `-o`/`--output=FILE` write to FILE; `--random-source=FILE` read random bytes from FILE; `-r`/`--repeat` allow repeated output lines; `-z`/`--zero-terminated` use NUL instead of newline. One optional FILE for line input; `-` or no FILE reads standard input.
- Behavior: write a random permutation of input lines, or of `-e` arguments, or of the `-i` range. With `-n` and stdin pipe input, reserve the requested count as lines arrive, as GNU does; regular files and `-e`/`-i` inputs use the full set. With `-r`, choose each output line independently and stop after COUNT when `-n` is given. Each output line ends with the selected delimiter.
- Exit status: 0 on success, 1 on usage, input, random-source, or output errors.
- Limits and portability: lines use dynamic buffers. The random source defaults to `/dev/urandom`. Exact permutations from random sources differ from GNU; a zero-filled source matches GNU's common deterministic cases.

## Black-room checks

Compared against host GNU `shuf` with `tests/extra-diff.sh` using `--random-source=/dev/zero` for deterministic stdout and status. Diagnostics are not byte-compared.
