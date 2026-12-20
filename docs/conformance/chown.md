# `chown` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/chown.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `chown [-h] owner[:group] file... | chown -R [-H|-L|-P] owner[:group] file...`
- Options: -h, -R, -H, -L, -P.
- Operands and behavior: Owner and optional group names or numeric IDs; recursive modes handle symlinks.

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
