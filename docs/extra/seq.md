# Spec sheet: `seq`

- White-room sources: GNU coreutils manual (`seq`) and FreeBSD base manual page (`seq`). Own words only; no reference source read.
- Synopsis: `seq [-w] [-f format] [-s string] [first [increment]] last`
- Options and operands: -w equal width, -f printf format, -s separator.
- Behavior: print a sequence of numbers.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
