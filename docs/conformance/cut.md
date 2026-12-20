# `cut` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/cut.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `cut -b list [-n] | cut -c list | cut -f list [-d delim] [-s] [file...]`
- Options: -b, -c, -d, -f, -n, -s.
- Operands and behavior: Selects byte, character or field ranges.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | cut -d, cut -c |
| Standard output format | Implemented; smoke-tested | cut -d, cut -c |
| Exit statuses | Implemented; smoke-tested | cut -d, cut -c |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
