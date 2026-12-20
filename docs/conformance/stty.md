# `stty` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/stty.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `stty [-a|-g] [operand...]`
- Options: -a, -g.
- Operands and behavior: Termios flags, control characters, baud rates, min/time, rows/cols and combination tokens (sane, raw, cooked, evenp, oddp, parity, ek). -g uses this implementation's round-trippable token format.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | stty -a, stty -g save/restore round-trip, separate option operands |
| Standard output format | Implemented; smoke-tested | stty pty assertions via python3 helper |
| Exit statuses | Implemented; smoke-tested | stty pty assertions via python3 helper |
| Diagnostics and error paths | Implemented; smoke-tested where applicable | Error-path assertions in tests/run.sh; wording is implementation-defined. |
| Locale and environment | Implemented; smoke-tested where applicable | C/C.UTF-8, invalid bytes and TZ checks in tests/run.sh; not every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
