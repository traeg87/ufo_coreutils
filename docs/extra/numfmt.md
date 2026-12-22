# Spec sheet: `numfmt`

- White-room sources: GNU coreutils manual (`numfmt`) and host `numfmt --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base with a smaller option set.
- Synopsis: `numfmt [OPTION]... [NUMBER]...`
- Options and operands: `-d`/`--delimiter=X`, `--field=FIELDS`, `--format=FORMAT`, `--from=UNIT`, `--from-unit=N`, `--grouping`, `--header[=N]`, `--invalid=MODE`, `--padding=N`, `--round=METHOD`, `--suffix=SUFFIX`, `--to=UNIT`, `--to-unit=N`, `--unit-separator=SEP`, `-z`/`--zero-terminated`, `--debug`. Numbers come from operands or standard input lines.
- Behavior: parse decimal numbers with optional SI, IEC, IEC-I, or auto suffixes according to `--from`; multiply by `--from-unit`; scale output to `--to` units with SI (1000) or IEC (1024) suffixes; divide by `--to-unit`. Field ranges use cut-style `N`, `N-`, `N-M`, `-M`, and `-` syntax with whitespace or a single-character delimiter. `--format` accepts one floating conversion with flags, width, precision, and optional grouping. `--round` accepts `up`, `down`, `from-zero`, `towards-zero`, and `nearest`. `--header` copies the first N input lines unchanged. `--invalid` accepts `abort`, `fail`, `warn`, and `ignore`. Padding and suffix text apply to the final output token.
- Exit status: 0 on success, 1 on usage errors, 2 on invalid numbers or output errors.
- Limits and portability: uses `long double` and locale grouping from `localeconv`. Option order is handled by this command itself so options can follow operands.

## Black-room checks

Compared against host GNU `numfmt` with `tests/extra-diff.sh` for scaling, byte and IEC suffixes, rounding modes, formats, grouping, padding, fields, headers, and invalid-number modes. Diagnostics are not byte-compared.
