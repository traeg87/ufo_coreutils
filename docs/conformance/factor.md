# `factor` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`factor`) and host `factor --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `factor [OPTION]... [NUMBER]...`
- Options and operands: `-h`/`--exponents`; decimal numbers as operands or whitespace-separated stdin tokens.
- Behavior: print prime factors in ascending order, `N:` for 0 and 1, exponent form `p^e` for repeated factors with `-h`; report bad tokens and continue with status 1.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | Decimal byte parsing; locale-independent |

## Variations and limits

See `docs/extra/factor.md`. Values are limited to 64-bit unsigned integers. Very hard semiprimes can take longer than GNU `factor`.
