# `ln` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/ln.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `ln [-fs] [-L|-P] source_file target_file | ln [-fs] [-L|-P] source_file... target_dir`
- Options: -f, -s, -L, -P (and -i as an extension).
- Operands and behavior: Default is physical (-P); -L resolves the source before linking.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | ln link count, ln -L, ln -P |
| Standard output format | Implemented; smoke-tested | ln link count, ln -L, ln -P |
| Exit statuses | Implemented; smoke-tested | ln link count, ln -L, ln -P |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
