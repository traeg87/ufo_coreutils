# `tty` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/tty.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `tty [-s]`
- Options: -s.
- Operands and behavior: Prints the terminal pathname; -s suppresses output and returns only status.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | tty on pipe (not a tty), tty -s, tty on pty (/dev/pts/...) |
| Standard output format | Implemented; smoke-tested | tty pipe and pty assertions |
| Exit statuses | Implemented; smoke-tested | tty pipe and pty assertions |
| Diagnostics and error paths | Implemented; smoke-tested where applicable | Error-path assertions in tests/run.sh; wording is implementation-defined. |
| Locale and environment | Implemented; smoke-tested where applicable | C/C.UTF-8, invalid bytes and TZ checks in tests/run.sh; not every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
