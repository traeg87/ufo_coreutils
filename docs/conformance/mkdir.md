# `mkdir` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/mkdir.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `mkdir [-m mode] [-p] dir...`
- Options: -m, -p.
- Operands and behavior: Creates directories with the requested mode and intermediate parents.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | mkdir -m |
| Standard output format | Implemented; smoke-tested | mkdir -m |
| Exit statuses | Implemented; smoke-tested | mkdir -m |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
