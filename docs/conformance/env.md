# `env` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/env.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `env [-i] [name=value]... [utility [argument...]]`
- Options: -i.
- Operands and behavior: Runs the utility in a modified environment; with no utility prints the environment.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | env -i |
| Standard output format | Implemented; smoke-tested | env -i |
| Exit statuses | Implemented; smoke-tested | env -i |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
