# `colcrt` white-room specification

## Goal

Strip underlining and overstrikes from nroff output. Options: - suppress underlining, -2 print all half-lines.

## Synopsis

```
colcrt [-] [-2] [file ...]
```

## Interface

Options: -, -2, --help, --version.

## Limits

Handles backspace and overstrike filtering, underscore underlining, `-`, and `-2` half-line spacing. Complex vertical line buffers are not implemented.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
