# `chgrp` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/chgrp.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `chgrp [-h] group file... | chgrp -R [-H|-L|-P] group file...`
- Options: -h, -R, -H, -L, -P.
- Operands and behavior: Group names and numeric GIDs. Recursive modes handle symlinks; cycle detection is built in.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | chgrp group, -h dangling symlink, -R -L symlink cycle, invalid group |
| Standard output format | Implemented; smoke-tested | chgrp group and -h/-R assertions; invalid group status |
| Exit statuses | Implemented; smoke-tested | chgrp group and -h/-R assertions; invalid group status |
| Diagnostics and error paths | Implemented; smoke-tested where applicable | Error-path assertions in tests/run.sh; wording is implementation-defined. |
| Locale and environment | Implemented; smoke-tested where applicable | C/C.UTF-8, invalid bytes and TZ checks in tests/run.sh; not every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
