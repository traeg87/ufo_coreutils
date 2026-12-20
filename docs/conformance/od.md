# `od` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/od.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `od [-v] [-A address_base] [-j skip] [-N count] [-t type_string]... [file...]`; XSI `od [-bcdosx] [file] [[+]offset[.][b]]`.
- Options: -A, -j, -N, -t, -v; XSI -b -c -d -o -s -x; -a -f -i -l -w supported as compatible extras.
- Operands and behavior: Address bases d/o/x/n; integer, float, char and named-character types; duplicate-line suppression; XSI offset operand (octal, decimal with `.`, 512-byte blocks with `b`); addresses start at the skipped offset.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | od -An -tx1, od -a, od -w, od -j, od file +4, od file 4. |
| Standard output format | Implemented; smoke-tested | od -An -tx1, od -a, od -w, od -j address base |
| Exit statuses | Implemented; smoke-tested | od -An -tx1, od -a, od -w |
| Diagnostics and error paths | Implemented; smoke-tested | od skip past end returns 1; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

The `-t` type `f` uses this implementation's format (`%15.7e` / `%23.14e`) and `-a` prints octal for bytes above 0x7f; both are POSIX-permitted formatting details. See DECISIONS.md.
