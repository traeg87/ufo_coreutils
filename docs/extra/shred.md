# Spec sheet: `shred`

- White-room sources: GNU coreutils manual (`shred`) and host `shred --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base with a smaller option set.
- Synopsis: `shred [OPTION]... FILE...`
- Options and operands: `-f`/`--force`, `-n N`/`--iterations=N`, `--random-source=FILE`, `-s N`/`--size=N`, `-u`/`--remove`, `-v`/`--verbose`, `-x`/`--exact`, `-z`/`--zero`. One or more FILE operands; `-` means standard output.
- Behavior: overwrite each regular file with random data for N passes (default 3). Without `-s`, a regular file is rounded up to a block boundary before overwriting unless `-x` is given. With `-s`, overwrite exactly that many bytes from the start. `-z` adds a final zero pass. `-u` removes the file after overwriting. `-f` changes permissions when needed to open for writing. Files are not created.
- Exit status: 0 on success, 1 on usage, open, read, write, or remove errors.
- Limits and portability: random source defaults to `/dev/urandom`. `--remove=HOW` optional values are not implemented; `-u`/`--remove` removes with `unlink`. Hardware and filesystem guarantees are outside this tool.

## Black-room checks

Compared against host GNU `shred` with `tests/extra-diff.sh` using `--random-source=/dev/zero` for deterministic file bytes, size rounding, fixed-size overwrite, and removal. Verbose diagnostics are not byte-compared.
