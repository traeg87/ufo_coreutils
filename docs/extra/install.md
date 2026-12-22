# Spec sheet: `install`

- White-room sources: GNU coreutils manual (`install`) and FreeBSD base manual page (`install`). Own words only; no reference source read.
- Synopsis: `install [option]... source dest`
- Options and operands: -d, -D, -m, -o, -g, -s, -p, -t DIR, -T, -C.
- Behavior: copy files and set attributes.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
