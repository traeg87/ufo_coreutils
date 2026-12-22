# `numfmt` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`numfmt`) and host `numfmt --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `numfmt [OPTION]... [NUMBER]...`
- Options and operands: delimiter, field ranges, format, from/to units and unit sizes, grouping, header, invalid mode, padding, rounding, suffix, unit separator, zero termination, and debug; operands or standard input lines.
- Behavior: parse and scale numbers; process selected fields; apply rounding, formatting, grouping, padding, and suffix text; handle headers and invalid modes with GNU exit statuses.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | `localeconv` grouping and decimal formatting |

## Variations and limits

See `docs/extra/numfmt.md`. Uses `long double`; extremely large values beyond its precision can differ.
