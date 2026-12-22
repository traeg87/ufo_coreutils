# `look` white-room specification

## Goal

Print lines from a sorted file that begin with a string. Options: -a use alternate dictionary, -d compare only letters, digits and blanks, -f ignore case, -t terminator.

## Synopsis

```
look [-adf] [-t term] string [file ...]
```

## Interface

Options: -a, -d, -f, -t char, --help, --version.

## Limits

Uses a linear scan over sorted input instead of binary search. `-t` is accepted; it does not cut the search key. Default file is /usr/share/dict/words.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
