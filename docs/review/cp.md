# Review note: `cp`

Source: `src/cp.c` (512 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Recursive copy closes each directory handle before recursing.
- Destination inside the source tree is diagnosed by `path_inside_dir()` before
  any copy starts; the same-file check uses `(st_dev, st_ino)`.
- Cycle detection tracks ancestor `(st_dev, st_ino)` pairs; symlink targets are
  read with a growing buffer.
- Short reads and writes go through `cu_write_all()`; `close()` errors change
  the status.
- `-p` restores owner, mode, and timestamps; `-f` removes the destination first;
  `-i` prompts; dangling symlink destination is refused without `-f`.
- Symlink, FIFO, socket, and device nodes follow the POSIX `-H`/`-L`/`-P` rules.

## Recursion fix (later pass)

- `copy_dir` is now iterative with an explicit directory stack; ancestor
  tracking uses the same stack depth. A 64 KiB stack buffer in `copy_data`
  became a static buffer so a 64 KiB stack limit works. Test `cp -R deep tree
  small stack` (600 levels).

## Not verified

- Cross-device copy to a read-only or full file system; ACL/xattr metadata
  (not in POSIX scope).
