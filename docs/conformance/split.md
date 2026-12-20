# `split` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/split.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `split [-a suffix_length] [-b n[k|m]] [-l line_count] [file [name]]`
- Options: -a, -b, -l.
- Operands and behavior: Creates lowercase alphabetic suffix files; default 1000 lines.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | split parts, split reassembly |
| Standard output format | Implemented; smoke-tested | split parts, split reassembly |
| Exit statuses | Implemented; smoke-tested | split parts, split reassembly |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
