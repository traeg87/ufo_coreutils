# `rev` white-room specification

## Goal

Reverse the characters of each input line. With -0, use NUL as the line separator.

## Synopsis

```
rev [-0] [file ...]
```

## Interface

Options: -0/--zero use NUL separator, --help, --version.

## Limits

Matches host rev for normal and NUL-separated input. Reverse characters as bytes; multibyte grapheme clusters are not reordered as UTF-8 characters.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
