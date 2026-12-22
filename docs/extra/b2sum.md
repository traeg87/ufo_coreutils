# Spec sheet: `b2sum`

- White-room sources: GNU coreutils manual (`b2sum`) and host `b2sum --help` text, plus RFC 7693 for BLAKE2b. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base with BLAKE2b checksum support.
- Synopsis: `b2sum [OPTION]... [FILE]...`
- Options and operands: `-b`/`--binary`, `-c`/`--check`, `-l BITS`/`--length=BITS`, `--tag`, `-t`/`--text`, `-z`/`--zero`, and check-only `--ignore-missing`, `--quiet`, `--status`, `--strict`, `--warn`. Files are operands; `-` or none reads standard input.
- Behavior: print BLAKE2b digests as lowercase hex. Default length is 512 bits; bit length must be a multiple of 8 up to 512, and 0 means the default. Default output is `hex  file` or `hex *file` with `-b`; `--tag` prints `BLAKE2b (file) = hex`. `-z` ends lines with NUL. With `-c`, verify checksum lines and print `file: OK` or `file: FAILED`; quiet suppresses OK lines; status suppresses all normal output; ignore-missing skips absent files; strict or warn reports malformed lines.
- Exit status: 0 on success, 1 on usage, input, write, or checksum failure.
- Limits and portability: streaming BLAKE2b implementation in this tree; no OpenSSL or external library. File-name escaping for unusual names is not implemented.

## Black-room checks

Compared against host GNU `b2sum` with `tests/extra-diff.sh` for empty, text, binary, wrapped zero, short digest, tag, and check output. Diagnostics are not byte-compared.
