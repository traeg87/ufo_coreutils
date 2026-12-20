# `head` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/head.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `head [-n number] [-c number] [file...]`
- Options: -n, -c.
- Operands and behavior: Negative forms output all but the last N lines/bytes.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | head -n 2, head -c 3 |
| Standard output format | Implemented; smoke-tested | head -n 2, head -c 3 |
| Exit statuses | Implemented; smoke-tested | head -n 2, head -c 3 |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
