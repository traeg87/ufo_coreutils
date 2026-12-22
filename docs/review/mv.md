# Review note: `mv`

Source: `src/mv.c` (267 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `move_one`, `EXDEV` fallback | Moving a symlink or FIFO across file systems when the destination already exists | Replace the destination (rename would do this on one file system) | Fixed: destination is unlinked (or an empty directory is removed) before `copy_tree()`; test `mv symlink overwrite cross-fs` |

## Checked and accepted

- Same-file detection uses `(st_dev, st_ino)`.
- Directory vs non-directory destination mismatches are diagnosed before any
  change.
- `-i` prompts once per destination; `-f` does not prompt.
- Cross-device copies preserve mode, owner, and timestamps and remove the source
  only after a successful copy.
- Directory handles are closed before recursion.

## Recursion fix (later pass)

- `copy_tree()` and `remove_tree()` are now iterative with explicit stacks;
  `copy_file_data` uses a static 64 KiB buffer. Tests: `mv deep tree small
  stack` (600 levels, 64 KiB stack). A failed cross-device copy can still leave
  a partial destination (diagnosed, status 1).

## Not verified

- Cross-device failure injection (ENOSPC, EIO) and interrupted copies.
