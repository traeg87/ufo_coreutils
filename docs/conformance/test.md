# `test` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/test.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `test expression`
- Options: Same operators as [; no closing bracket.
- Operands and behavior: Implements file tests, string tests, integer comparisons and boolean operators.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | test -gt/-eq/-a |
| Standard output format | Implemented; smoke-tested | test -gt/-eq/-a |
| Exit statuses | Implemented; smoke-tested | test -gt/-eq/-a |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
