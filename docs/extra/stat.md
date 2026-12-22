# Spec sheet: `stat`

- White-room sources: GNU coreutils manual (`stat`) and FreeBSD base manual page (`stat`). Own words only; no reference source read.
- Synopsis: `stat [option]... file...`
- Options and operands: -c format, -f file system, -L follow links, -t terse; % format escapes.
- Behavior: display file or file system status.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers. In the BSD profile, default output follows the FreeBSD field line, `-t` sets the strftime timestamp format, `-x` prints verbose output, and `%#Xf` flags and `%SB` birth time are placeholders on Linux.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
