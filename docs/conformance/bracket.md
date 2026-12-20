# `[` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/test.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `[ expression ]`
- Options: Test operators: -b -c -d -e -f -g -h -L -n -p -r -S -s -t -u -w -x -z, = != -eq -ne -lt -le -gt -ge, !, -a, -o, ( )
- Operands and behavior: Alias of test; the closing ] is required as the last operand.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | [ alias |
| Standard output format | Implemented; smoke-tested | [ alias |
| Exit statuses | Implemented; smoke-tested | [ alias |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
