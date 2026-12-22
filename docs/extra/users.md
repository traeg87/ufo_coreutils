# Spec sheet: `users`

- White-room sources: GNU coreutils manual (`users`) and FreeBSD base manual page (`users`). Own words only; no reference source read.
- Synopsis: `users [file]`
- Options and operands: optional alternate utmp file.
- Behavior: print login names of users currently logged in.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
