# `pr` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pr.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `pr [+page] [-column] [-a] [-d] [-e[char][gap]] [-f|-F] [-h header] [-i[char][gap]] [-l lines] [-m] [-n[char][digits]] [-o margin] [-r] [-s[char]] [-t] [-w width] [file...]`
- Options: All POSIX options above.
- Operands and behavior: Header/trailer layout, form feeds, multi-column layout, tab expansion/compression and merging.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | pr -t -n, pr -t -2, pr -e, pr -i, pr -n width/sep |
| Standard output format | Implemented; smoke-tested | pr -t -n, pr -t -2, pr -e, pr -i, pr -n width/sep |
| Exit statuses | Implemented; smoke-tested | pr -t -n, pr -t -2, pr -e, pr -i, pr -n width/sep |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
