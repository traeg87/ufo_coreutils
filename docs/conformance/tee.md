# `tee` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/tee.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `tee [-a] [-i] [file...]`
- Options: -a, -i.
- Operands and behavior: Copies standard input to standard output and files; -i ignores SIGINT.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | tee |
| Standard output format | Implemented; smoke-tested | tee |
| Exit statuses | Implemented; smoke-tested | tee |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
