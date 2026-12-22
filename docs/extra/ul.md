# `ul` white-room specification

## Goal

Filter nroff underlining sequences. Options: -i indicate underlining on separate line, -t/-T terminal, --help, --version.

## Synopsis

```
ul [-i] [-t terminal] [file ...]
```

## Interface

Options: -i, -t terminal, -T terminal, --help, --version.

## Limits

Basic backspace underscore/overstrike removal. Terminal capability selection and separate underline lines are not complete.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
