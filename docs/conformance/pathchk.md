# `pathchk` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pathchk.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `pathchk [-p] pathname...`
- Options: -p.
- Operands and behavior: Checks pathname length and character validity; -p applies POSIX minimum limits.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | pathchk |
| Standard output format | Implemented; smoke-tested | pathchk |
| Exit statuses | Implemented; smoke-tested | pathchk |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
