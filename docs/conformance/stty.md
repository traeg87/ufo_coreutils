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
| Options and operands | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Standard output format | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Exit statuses | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
