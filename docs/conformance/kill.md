# `kill` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/kill.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `kill [-s signal_name] pid... | kill -l [exit_status]`
- Options: -s, -l, plus -signal form.
- Operands and behavior: Uses the POSIX signal name table; kill -0 is supported.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | kill -0, -s TERM, -l 15, -l 137, invalid pid |
| Standard output format | Implemented; smoke-tested | kill signal delivery and -l mapping assertions |
| Exit statuses | Implemented; smoke-tested | kill signal delivery and -l mapping assertions |
| Diagnostics and error paths | Implemented; smoke-tested where applicable | Error-path assertions in tests/run.sh; wording is implementation-defined. |
| Locale and environment | Implemented; smoke-tested where applicable | C/C.UTF-8, invalid bytes and TZ checks in tests/run.sh; not every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
