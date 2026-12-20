# `nl` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/nl.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `nl [-p] [-b type] [-d delim] [-f type] [-h type] [-i incr] [-l num] [-n format] [-s sep] [-v startnum] [-w width] [file]`
- Options: -p, -b, -d, -f, -h, -i, -l, -n, -s, -v, -w.
- Operands and behavior: Logical page sections and blank-line grouping follow POSIX; unnumbered lines are padded with spaces.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | nl, nl -l group blank |
| Standard output format | Implemented; smoke-tested | nl, nl -l group blank |
| Exit statuses | Implemented; smoke-tested | nl, nl -l group blank |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
