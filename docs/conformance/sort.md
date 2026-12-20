# `sort` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/sort.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `sort [-bcCdfi] [-k keydef] [-m] [-n] [-o output] [-r] [-t char] [-u] [file...]`
- Options: All POSIX options above.
- Operands and behavior: LC_COLLATE collation; -m is a streaming k-way merge of sorted inputs; -o handles an input file safely.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | sort -k2 -n, -c, -u, -r, -o, -m, -m -u |
| Standard output format | Implemented; smoke-tested | sort -k2 -n, -c, -u, -r, -o, -m, -m -u |
| Exit statuses | Implemented; smoke-tested | sort -k2 -n, -c, -u, -r, -o, -m, -m -u |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
