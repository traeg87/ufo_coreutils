# Spec sheet: `groups`

- White-room sources: GNU coreutils manual (`groups`) and FreeBSD base manual page (`groups`). Own words only; no reference source read.
- Synopsis: `groups [user...]`
- Options and operands: user operands; current process groups when omitted.
- Behavior: print group memberships.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
