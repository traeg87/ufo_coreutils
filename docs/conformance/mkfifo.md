# `mkfifo` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/mkfifo.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `mkfifo [-m mode] file...`
- Options: -m.
- Operands and behavior: Creates named pipes with the requested mode.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | mkfifo |
| Standard output format | Implemented; smoke-tested | mkfifo |
| Exit statuses | Implemented; smoke-tested | mkfifo |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
