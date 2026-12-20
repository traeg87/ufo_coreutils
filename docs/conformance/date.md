# `date` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/date.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `date [-u] [+format] | date [-u] mmddhhmm[[cc]yy]`
- Options: -u.
- Operands and behavior: Format output uses strftime; setting the system clock needs appropriate privilege.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | date -u +%Y-%m-%d |
| Standard output format | Implemented; smoke-tested | date -u +%Y-%m-%d |
| Exit statuses | Implemented; smoke-tested | date -u +%Y-%m-%d |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
