# `uname` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/uname.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `uname [-amnrsv]`
- Options: -a, -m, -n, -r, -s, -v.
- Operands and behavior: Uses uname(2); -a combines the supported fields.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | uname -s |
| Standard output format | Implemented; smoke-tested | uname -s |
| Exit statuses | Implemented; smoke-tested | uname -s |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
