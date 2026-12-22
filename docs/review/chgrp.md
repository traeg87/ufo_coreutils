# Review note: `chgrp`

Source: `src/chgrp.c` (175 lines; rewritten walker ~240 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `walk` | `chgrp -R` on a very deep directory tree | No stack overflow | Fixed: iterative stack (enter/action items); children before directory; test `chgrp -R deep tree small stack` (600 levels, 64 KiB stack) |

## Checked and accepted

- Group names and numeric GIDs are validated; numeric values at or above
  `(gid_t)-1` are rejected.
- `-h` uses `lchown()`, `-H`/`-L`/`-P` follow rules are applied, and visited
  `(dev, ino)` pairs prevent symlink cycles under `-L`.
- Default for `-R` without `-P`/`-H`/`-L` is `-P` (documented decision).
- Unprivileged callers clear setuid/setgid on regular files after a change.
- Errors set status 1 and the walk continues.

## Not verified

- Permission failures as a non-root user changing to another group; large
  `/etc/group` files.
