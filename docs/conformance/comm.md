# `comm` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/comm.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `comm [-123] file1 file2`
- Options: -1, -2, -3.
- Operands and behavior: Suppresses the selected columns; inputs are compared in LC_COLLATE order.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | comm -12 |
| Standard output format | Implemented; smoke-tested | comm -12 |
| Exit statuses | Implemented; smoke-tested | comm -12 |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
