# `wall` white-room specification

## Goal

Write a broadcast message to logged-in users. Options: -n no banner, -g group filter, -t timeout.

## Synopsis

```
wall [-n] [-g group] [-t timeout] [file | message]
```

## Interface

Options: -n, -g group, -t timeout, --help, --version.

## Limits

Reads the message from a file or operand or standard input and writes to /dev terminals found in utmp. Group filtering and timeout are accepted without full effect.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
