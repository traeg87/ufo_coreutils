# `du` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/du.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `du [-a|-s] [-kx] [-H|-L] [file...]`
- Options: -a, -s, -k, -x, -H, -L.
- Operands and behavior: Default units are 512-byte blocks; -k uses 1024. Deduplicates hard links and detects directory cycles.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | du status |
| Standard output format | Implemented; smoke-tested | du status |
| Exit statuses | Implemented; smoke-tested | du status |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
