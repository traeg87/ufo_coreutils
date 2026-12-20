# `unexpand` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/unexpand.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `unexpand [-a] [-t tablist] [file...]`
- Options: -a, -t.
- Operands and behavior: Converts spaces to tabs using tab stops.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | unexpand |
| Standard output format | Implemented; smoke-tested | unexpand |
| Exit statuses | Implemented; smoke-tested | unexpand |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
