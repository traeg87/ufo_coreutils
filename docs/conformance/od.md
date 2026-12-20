# `od` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/od.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `od [-v] [-A address_base] [-j skip] [-N count] [-t type_string]... [file...]`
- Options: -A, -j, -N, -t, -v; XSI -b -c -d -o -s -x; -a -f -i -l -w supported as compatible extras.
- Operands and behavior: Address bases d/o/x/n; integer, float, char and named-character types; duplicate-line suppression.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | od -An -tx1, od -a, od -w |
| Standard output format | Implemented; smoke-tested | od -An -tx1, od -a, od -w |
| Exit statuses | Implemented; smoke-tested | od -An -tx1, od -a, od -w |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
