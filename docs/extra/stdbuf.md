# Spec sheet: `stdbuf`

- White-room sources: GNU coreutils manual (`stdbuf`) and FreeBSD base manual page (`stdbuf`). Own words only; no reference source read.
- Synopsis: `stdbuf [option]... command [arg]...`
- Options and operands: -i, -o, -e modes L, 0, or a byte size; attached forms -oL, --output=MODE.
- Behavior: run a command with modified buffering.
- Exit status: 0 on success, 1 for runtime errors, 2 for usage errors where applicable (see GNU/BSD manuals for command-specific statuses such as `chroot` 125/126/127 and `stdbuf` 125).
- Limits and portability: dynamic buffers for paths, lines, and lists; no recursion on directory depth; no fixed path buffers. In ASan builds, `libstdbuf.so` is built without sanitizer flags and `stdbuf` adds `verify_asan_link_order=0` to `ASAN_OPTIONS` so the preload library loads in sanitized utilities and host commands.

## Black-room checks

Compared against host GNU tools with `tests/extra-diff.sh`. Differences are recorded in `DIFFERENTIAL.md`.
