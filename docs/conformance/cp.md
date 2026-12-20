# `cp` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/cp.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `cp [-f|-i] [-H|-L|-P] [-p] [-R] source_file target_file`
- Options: -f, -i, -H, -L, -P, -p, -R/-r.
- Operands and behavior: Recursive copy preserves symlinks, FIFOs and device files as permitted; -p preserves mode, owner and times.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | cp, cp -R file |
| Standard output format | Implemented; smoke-tested | cp, cp -R file |
| Exit statuses | Implemented; smoke-tested | cp, cp -R file |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
