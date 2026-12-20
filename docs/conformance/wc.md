# `wc` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/wc.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `wc [-c|-m] [-lw] [file...]`
- Options: -c, -m, -l, -w.
- Operands and behavior: Counts bytes, characters, lines and words; -m uses multibyte decoding.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | wc -l, wc -c |
| Standard output format | Implemented; smoke-tested | wc -l, wc -c |
| Exit statuses | Implemented; smoke-tested | wc -l, wc -c |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
