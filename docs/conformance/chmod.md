# `chmod` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/chmod.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `chmod [-R] mode file...`
- Options: -R.
- Operands and behavior: Octal and symbolic modes, including X, s, t. Recursion does not follow symlinks.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | chmod 755 |
| Standard output format | Implemented; smoke-tested | chmod 755 |
| Exit statuses | Implemented; smoke-tested | chmod 755 |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
