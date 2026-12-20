# `df` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/df.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `df [-k] [-P|-t] [file...]`
- Options: -k, -P, -t.
- Operands and behavior: Uses statvfs; reads /etc/mtab or /proc/self/mounts when present. -P emits the portable one-line format; -t adds total space.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | df, df -P header, df -t total column |
| Standard output format | Implemented; smoke-tested | df, df -P header, df -t total column |
| Exit statuses | Implemented; smoke-tested | df, df -P header, df -t total column |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
