# `basename` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/basename.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `basename string [suffix]`
- Options: None.
- Operands and behavior: Removes the suffix only when it differs from the remaining name; no options.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | basename, basename suffix |
| Standard output format | Implemented; smoke-tested | basename, basename suffix |
| Exit statuses | Implemented; smoke-tested | basename, basename suffix |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
