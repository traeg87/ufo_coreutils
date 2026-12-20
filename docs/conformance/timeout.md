# `timeout` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/timeout.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `timeout [-f] [-k time] [-p] [-s signal] duration utility [argument...]`
- Options: -f, -k, -p, -s.
- Operands and behavior: Runs the utility with a time limit and forwards the selected signal on expiry.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | timeout success/child/expiry |
| Standard output format | Implemented; smoke-tested | timeout success/child/expiry |
| Exit statuses | Implemented; smoke-tested | timeout success/child/expiry |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
