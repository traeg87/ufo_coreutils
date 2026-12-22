# `col` white-room specification

## Goal

Filter reverse line feeds and control characters. Options: -b no backspaces, -f permit forward half-line feeds, -p pass unknown controls, -h convert spaces to tabs, -x convert tabs to spaces, -l lines buffer size.

## Synopsis

```
col [-bfphx] [-l num]
```

## Interface

Options: -b, -f, -p, -h, -x, -l num, --help, --version.

## Limits

Handles overstrike cells, carriage return, backspace, escape sequences, tabs, `-b` (keep the last character per cell), `-h` (spaces to tabs), `-x` (tabs to spaces), and `-p`. `-h` with `-x` exits 1. Half-line feed and full reverse-line-feed buffering are not complete.

## Verification

Focused cases are in `tests/dropin.sh` and `tests/extra-diff.sh`.
