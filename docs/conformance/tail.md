# `tail` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/tail.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `tail [-f] [-c number|-n number] [-r] [file]`
- Options: -f, -c, -n, -r.
- Operands and behavior: Regular files use seeking; pipes and FIFOs use buffered last-N logic; -f on pipes exits at EOF.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | tail -n 2, tail -n +4, tail -f pipe exits |
| Standard output format | Implemented; smoke-tested | tail -n 2, tail -n +4, tail -f pipe exits |
| Exit statuses | Implemented; smoke-tested | tail -n 2, tail -n +4, tail -f pipe exits |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
