# `rm` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/rm.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `rm [-f|-i] [-R|-r] file...`
- Options: -f, -i, -R/-r.
- Operands and behavior: Recursive removal refuses to remove . and .. and uses no directory traversal helper.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | rm, rm -r |
| Standard output format | Implemented; smoke-tested | rm, rm -r |
| Exit statuses | Implemented; smoke-tested | rm, rm -r |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
