# `echo` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/echo.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `echo [-n] [string...]`
- Options: -n (no trailing newline).
- Operands and behavior: Interprets the XSI backslash escapes (\a \b \c \f \n \r \t \v \\ \0nnn).

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | echo default, echo -n, echo escape |
| Standard output format | Implemented; smoke-tested | echo default, echo -n, echo escape |
| Exit statuses | Implemented; smoke-tested | echo default, echo -n, echo escape |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
