# Spec sheet: `basenc`

- White-room sources: GNU coreutils manual (`basenc`), host `basenc --help` text, RFC 4648, and the ZeroMQ Z85 specification. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base with a smaller option set.
- Synopsis: `basenc [OPTION]... [FILE]`
- Options and operands: encoding selectors `--base64`, `--base64url`, `--base58`, `--base32`, `--base32hex`, `--base16`, `--base2msbf`, `--base2lsbf`, and `--z85`; `-d`/`--decode`; `-i`/`--ignore-garbage`; `-w COLS`/`--wrap=COLS` (default 76; 0 disables wrapping). One optional FILE; `-` or no FILE reads standard input.
- Behavior: encode with the selected alphabet and wrapping; base64 and base32 forms use `=` padding, base16 uses uppercase hex, base2 emits bits in the selected bit order, base58 uses the Bitcoin alphabet, and z85 requires 4-byte encode groups and 5-character decode groups. Decode skips newlines, ignores other non-alphabet bytes only with `-i`, validates padding and unused bits for fixed-width forms, and reports invalid input with status 1.
- Exit status: 0 on success, 1 on usage, input, or write errors.
- Limits and portability: reads the input into memory for base conversion forms; fixed-width forms could stream but share the same path here. No external libraries.

## Black-room checks

Compared against host GNU `basenc` with `tests/extra-diff.sh` for each encoding, decoding, wrapping, and invalid input. Diagnostics are not byte-compared.
