# `column` white-room specification

## Goal

Format input into columns. With -t, split rows into a table and pad columns. Options: -t table, -s input separator, -o output separator, -c width, -x fill rows, -L keep empty lines.

## Synopsis

```
column [-t] [-s sep] [-o sep] [-c width] [-x] [file]
```

## Interface

Options: -t, -s sep, -o sep, -c width, -x, -L, --help, --version.

## Limits

Table mode and list mode match host column for simple input, including tab-stop column layout, fill rows, output separators, and empty-line handling with `-L`. Advanced util-linux table options (JSON, column hiding, wrapping, tree) are not implemented.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
