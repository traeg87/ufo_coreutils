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
| Options and operands | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Standard output format | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Exit statuses | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

built
