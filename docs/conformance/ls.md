# `ls` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/ls.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `ls [-aAcCdFgHiklLmnopqRrSsStu1x] [file...]`
- Options: All POSIX options listed in the synopsis.
- Operands and behavior: Locale column widths via wcwidth; long format totals; column layout chosen on terminals or COLUMNS.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | ls -1/-a/-m/-d/-F/-l/-r/-S/-C |
| Standard output format | Implemented; smoke-tested | ls -1/-a/-m/-d/-F/-l/-r/-S/-C |
| Exit statuses | Implemented; smoke-tested | ls -1/-a/-m/-d/-F/-l/-r/-S/-C |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
