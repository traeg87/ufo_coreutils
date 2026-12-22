# Spec sheet: `nproc`

- White-room sources: GNU coreutils manual (`nproc`) and FreeBSD base manual page (`nproc`). Own words only; no reference source read.
- Synopsis: `nproc [option]...`
- Options and operands: --all, --ignore=N.
- Behavior: print the number of processing units available.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
