# Spec sheet: `truncate`

- White-room sources: GNU coreutils manual (`truncate`) and FreeBSD base manual page (`truncate`). Own words only; no reference source read.
- Synopsis: `truncate [option]... file...`
- Options and operands: -s size, -c no create, -o, -r reference; size prefixes + - < > / % and suffixes K M G T P.
- Behavior: shrink or extend files to a size.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
