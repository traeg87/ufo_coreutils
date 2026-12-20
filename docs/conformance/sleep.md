# `sleep` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/sleep.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `sleep time...`
- Options: None.
- Operands and behavior: Accepts fractional seconds and sums multiple operands.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | sleep 0, fractional and multiple operands, invalid and negative values, usage error |
| Standard output format | Implemented; smoke-tested | sleep smoke assertions |
| Exit statuses | Implemented; smoke-tested | sleep smoke assertions |
| Diagnostics and error paths | Implemented; smoke-tested where applicable | Error-path assertions in tests/run.sh; wording is implementation-defined. |
| Locale and environment | Implemented; smoke-tested where applicable | C/C.UTF-8, invalid bytes and TZ checks in tests/run.sh; not every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
