# `truncate` implementation checklist

Non-POSIX utility. White-room sources: GNU coreutils manual and FreeBSD manual page for `truncate`. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `truncate [option]... file...`
- Options and operands: -s size, -c no create, -o, -r reference; size prefixes + - < > / % and suffixes K M G T P.
- Behavior: shrink or extend files to a size; common GNU/BSD behavior, GNU meaning where options conflict.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/extra.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/extra.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/extra.sh |
| Diagnostics and error paths | Implemented; tested | tests/extra.sh |
| Locale and environment | Implemented where applicable | C locale tested; environment-dependent paths use system APIs |

## Variations and limits

See `docs/extra/DECISIONS.md` and the spec sheet in `docs/extra/`.
