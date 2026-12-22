# `hexdump` white-room specification

## Goal

Display bytes in several formats. Options: -C canonical, -b octal bytes, -c characters, -d decimal words, -o octal words, -x hex words, -X hex bytes, -s skip, -n length, -v no squeezing.

## Synopsis

```
hexdump [-bCcdooxX] [-s off] [-n len] [-v] [file]
```

## Interface

Options: -b -C -c -d -e -f -n -o -s -v -x -X, --help, --version.

## Limits

Matches host hexdump for canonical, byte, word, and custom formats on partial and full lines. `-e` and `-f` support common format units: address (`%_a`/`%_A`), byte and word numeric fields, character (`%_c`), named character (`%_u`), printable (`%_p`), literal text, and newline splitting. Complex format arithmetic and all floating conversions are not implemented.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
