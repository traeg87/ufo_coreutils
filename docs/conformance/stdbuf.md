# `stdbuf` implementation checklist

Non-POSIX utility. White-room sources: GNU coreutils manual and FreeBSD manual page for `stdbuf`. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `stdbuf [option]... command [arg]...`
- Options and operands: -i, -o, -e modes L, 0, or a byte size; attached forms -oL, --output=MODE.
- Behavior: run a command with modified buffering; common GNU/BSD behavior, GNU meaning where options conflict.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/extra.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/extra.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/extra.sh |
| Diagnostics and error paths | Implemented; tested | tests/extra.sh |
| Locale and environment | Implemented where applicable | C locale tested; environment-dependent paths use system APIs |

## Variations and limits

See `docs/extra/DECISIONS.md` and the spec sheet in `docs/extra/`. The ASan preload path is covered by `build.sh` and `tests/extra.sh`.
