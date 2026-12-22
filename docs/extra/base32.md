# Spec sheet: `base32`

- White-room sources: GNU coreutils manual (`base32`), host `base32 --help` text, and RFC 4648. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base with GNU options used where they conflict.
- Synopsis: `base32 [OPTION]... [FILE]`
- Options and operands: `-d`/`--decode`, `-i`/`--ignore-garbage`, `-w COLS`/`--wrap=COLS` (default 76; `0` disables wrapping). One optional FILE; `-` or no FILE reads standard input.
- Behavior: encode bytes with the RFC 4648 base32 alphabet and `=` padding; wrap encoded output at COLS columns and end each non-empty output with a newline unless COLS is 0. Decode accepts newlines anywhere, accepts missing padding, validates padding and unused trailing bits, and ignores other non-alphabet characters only with `-i`. Invalid input writes the already decoded bytes for completed groups, reports an error, and exits 1.
- Exit status: 0 on success, 1 on usage, input, or runtime errors.
- Limits and portability: streams input and output in fixed-size chunks; no fixed path buffers.

## Black-room checks

Compared against host GNU `base32` with `tests/extra-diff.sh` and randomized round-trip checks. Diagnostics are not byte-compared; status and stdout are checked.
