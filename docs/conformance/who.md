# `who` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/who.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `who [-abdHlmpqrsTtu] [file]`
- Options: All POSIX record-selection options; -v accepted as a no-op.
- Operands and behavior: Reads the utmpx database; alternate files use utmpxname where available; idle time comes from /dev/<line> access time. -T shows writable state.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | who status, who -q, who -b |
| Standard output format | Implemented; smoke-tested | who status, who -q, who -b |
| Exit statuses | Implemented; smoke-tested | who status, who -q, who -b |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
