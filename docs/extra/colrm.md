# `colrm` white-room specification

## Goal

Remove one or more columns from each line of standard input. Columns are numbered from 1. If end is omitted, remove from start to the end of the line.

## Synopsis

```
colrm [start [end]]
```

## Interface

Operands: start, end (decimal positive integers). --help, --version.

## Limits

Matches host colrm for plain text. Tab expansion is approximate.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
