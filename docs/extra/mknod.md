# Spec sheet: `mknod`

- White-room sources: GNU coreutils manual (`mknod`) and FreeBSD base manual page (`mknod`). Own words only; no reference source read.
- Synopsis: `mknod [-m mode] name type [major minor]`
- Options and operands: -m mode; types b, c/u, p/fifo.
- Behavior: make block or character special files.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
