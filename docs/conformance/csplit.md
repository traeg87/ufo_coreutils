# `csplit` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/csplit.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `csplit [-ks] [-f prefix] [-n number] file arg...`
- Options: -k, -s, -f, -n.
- Operands and behavior: Line numbers, /BRE/[offset], %BRE%[offset], and {n}/{*} repeat operands; escaped delimiters in BREs are accepted.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | csplit splits, prefix/digits, regex, offset, repeat, escaped delimiter, cleanup |
| Standard output format | Implemented; smoke-tested | csplit splits, prefix/digits, regex, offset, repeat, escaped delimiter, cleanup |
| Exit statuses | Implemented; smoke-tested | csplit splits, prefix/digits, regex, offset, repeat, escaped delimiter, cleanup |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
