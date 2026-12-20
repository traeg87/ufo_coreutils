# `dd` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/dd.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `dd [operand=value]...`
- Options: if=, of=, bs=, ibs=, obs=, cbs=, count=, skip=, seek=, conv= (ascii ebcdic ibm lcase ucase swab notrunc noerror sync excl nocreat block unblock).
- Operands and behavior: Statistics go to standard error. EBCDIC/ASCII conversion uses static code-page 037/500 tables.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | dd copy, conv=ucase, swab, seek, skip/count, ebcdic/ascii, block/unblock |
| Standard output format | Implemented; smoke-tested | dd copy, conv=ucase, swab, seek, skip/count, ebcdic/ascii, block/unblock |
| Exit statuses | Implemented; smoke-tested | dd copy, conv=ucase, swab, seek, skip/count, ebcdic/ascii, block/unblock |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
