# `printf` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/printf.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `printf format [argument...]`
- Options: None.
- Operands and behavior: Conversions %b %c %d %i %o %u %x %X %f %e %E %g %G %s %%; flags, width, precision and *; character constants; escapes.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | printf format, printf %b, char constant |
| Standard output format | Implemented; smoke-tested | printf format, printf %b, char constant |
| Exit statuses | Implemented; smoke-tested | printf format, printf %b, char constant |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
