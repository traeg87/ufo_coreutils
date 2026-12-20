# `id` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/id.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `id [-Ggnru] [user]`
- Options: -G, -g, -n, -r, -u.
- Operands and behavior: Prints user/group identities with name lookup fallback.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | id -u |
| Standard output format | Implemented; smoke-tested | id -u |
| Exit statuses | Implemented; smoke-tested | id -u |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
