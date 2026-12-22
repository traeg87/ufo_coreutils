# `stat` implementation checklist

Non-POSIX utility. White-room sources: GNU coreutils manual and FreeBSD manual page for `stat`. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `stat [option]... file...`
- Options and operands: -c format, -f file system, -L follow links, -t terse; % format escapes.
- Behavior: display file or file system status; common GNU/BSD behavior, GNU meaning where options conflict.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/extra.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/extra.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/extra.sh |
| Diagnostics and error paths | Implemented; tested | tests/extra.sh |
| Locale and environment | Implemented where applicable | C locale tested; environment-dependent paths use system APIs |

## Variations and limits

See `docs/extra/DECISIONS.md` and the spec sheet in `docs/extra/`. In the BSD profile, default output follows the FreeBSD field line, `-t` sets the timestamp format, and `-x` gives verbose output.
