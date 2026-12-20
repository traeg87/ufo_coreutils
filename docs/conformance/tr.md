# `tr` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/tr.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `tr [-c|-C] [-ds] string1 [string2]`
- Options: -c, -C, -d, -s.
- Operands and behavior: Character translation, deletion and squeezing with bracket/escape set syntaxes.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | tr upper/deletion/squeeze |
| Standard output format | Implemented; smoke-tested | tr upper/deletion/squeeze |
| Exit statuses | Implemented; smoke-tested | tr upper/deletion/squeeze |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
