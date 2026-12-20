# `join` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/join.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `join [-a n|-v n] [-e string] [-o list] [-t char] [-1 field] [-2 field] file1 file2`
- Options: -a, -e, -o, -t, -v, -1, -2.
- Operands and behavior: Joins on a common field in collation order.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | join, join -a1 -e -o |
| Standard output format | Implemented; smoke-tested | join, join -a1 -e -o |
| Exit statuses | Implemented; smoke-tested | join, join -a1 -e -o |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
