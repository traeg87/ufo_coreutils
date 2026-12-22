# Spec sheet: `sha224sum`

- White-room sources: GNU coreutils manual (`sha224sum`) and FreeBSD base manual page (`sha224sum`). Own words only; no reference source read.
- Synopsis: `sha224sum [option]... [file]...`
- Options and operands: -b, -t, -c, --check, --tag, --quiet, --status, --warn, --strict.
- Behavior: print or check SHA-224 message digests.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
