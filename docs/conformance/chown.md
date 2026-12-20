# `chown` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/chown.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `chown [-h] owner[:group] file... | chown -R [-H|-L|-P] owner[:group] file...`
- Options: -h, -R, -H, -L, -P.
- Operands and behavior: Owner and optional group names or numeric IDs; recursive modes handle symlinks.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | chown :gid, -h dangling symlink, -R -L symlink cycle, invalid user |
| Standard output format | Implemented; smoke-tested | chown :gid and -h/-R assertions; invalid user status |
| Exit statuses | Implemented; smoke-tested | chown :gid and -h/-R assertions; invalid user status |
| Diagnostics and error paths | Implemented; smoke-tested where applicable | Error-path assertions in tests/run.sh; wording is implementation-defined. |
| Locale and environment | Implemented; smoke-tested where applicable | C/C.UTF-8, invalid bytes and TZ checks in tests/run.sh; not every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
