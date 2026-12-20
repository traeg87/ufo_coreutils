# `cmp` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/cmp.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `cmp [-l|-s] file1 file2`
- Options: -l (list differences), -s (silent).
- Operands and behavior: Byte comparison; skip operands are not part of POSIX.2024 cmp.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | cmp different, cmp same |
| Standard output format | Implemented; smoke-tested | cmp different, cmp same |
| Exit statuses | Implemented; smoke-tested | cmp different, cmp same |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
