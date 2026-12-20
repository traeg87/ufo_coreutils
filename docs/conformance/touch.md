# `touch` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/touch.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `touch [-acm] [-r ref_file|-t time|-d date_time] file...`
- Options: -a, -c, -m, -r, -t, -d.
- Operands and behavior: -t accepts [[CC]YY]MMDDhhmm[.SS]; -d accepts YYYY-MM-DD[T ]hh:mm:ss[.frac][Z].

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | touch, touch -d status/invalid |
| Standard output format | Implemented; smoke-tested | touch, touch -d status/invalid |
| Exit statuses | Implemented; smoke-tested | touch, touch -d status/invalid |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
