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
| Options and operands | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Standard output format | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Exit statuses | Implemented; not directly tested | Build check only (no direct smoke assertion) |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

built
