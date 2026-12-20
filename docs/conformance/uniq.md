# `uniq` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/uniq.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `uniq [-c|-d|-u] [-f fields] [-s chars] [input_file [output_file]]`
- Options: -c, -d, -u, -f, -s.
- Operands and behavior: Compares adjacent lines; -f/-s skip fields/characters.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | uniq -c |
| Standard output format | Implemented; smoke-tested | uniq -c |
| Exit statuses | Implemented; smoke-tested | uniq -c |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
