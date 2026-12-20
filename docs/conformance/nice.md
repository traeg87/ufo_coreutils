# `nice` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/nice.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `nice [-n increment] utility [argument...]`
- Options: -n.
- Operands and behavior: Changes niceness by the requested amount and executes the utility.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | nice -n 5, missing utility (127), usage error |
| Standard output format | Implemented; smoke-tested | nice status and missing-utility assertions |
| Exit statuses | Implemented; smoke-tested | nice status and missing-utility assertions |
| Diagnostics and error paths | Implemented; smoke-tested where applicable | Error-path assertions in tests/run.sh; wording is implementation-defined. |
| Locale and environment | Implemented; smoke-tested where applicable | C/C.UTF-8, invalid bytes and TZ checks in tests/run.sh; not every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
