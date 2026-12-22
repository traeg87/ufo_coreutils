# `fmt` implementation checklist

Non-POSIX utility. White-room sources: GNU coreutils manual and FreeBSD manual page for `fmt`. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `fmt [-c] [-g goal] [-p prefix] [-s] [-t] [-u] [-w width] [file...]`
- Options and operands: -w width (0 puts one word per line), -g goal (default 14/15 of width), -s split only, -p prefix, -c crown margin, -t tagged paragraph, -u uniform spacing; -b is rejected.
- Behavior: paragraph formatter with the GNU `fmt` line-breaking cost and tie order, sentence punctuation handling, and input spacing preservation; long words are not split. GNU meaning is used where options conflict.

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
