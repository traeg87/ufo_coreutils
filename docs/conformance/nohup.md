# `nohup` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/nohup.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `nohup utility [argument...]`
- Options: None.
- Operands and behavior: Ignores SIGHUP and redirects output to nohup.out when stdout is a terminal.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | nohup redirected output, missing utility (127), pty stdout to nohup.out |
| Standard output format | Implemented; smoke-tested | nohup pipe and pty assertions |
| Exit statuses | Implemented; smoke-tested | nohup pipe and pty assertions |
| Diagnostics and error paths | Implemented; smoke-tested where applicable | Error-path assertions in tests/run.sh; wording is implementation-defined. |
| Locale and environment | Implemented; smoke-tested where applicable | C/C.UTF-8, invalid bytes and TZ checks in tests/run.sh; not every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
