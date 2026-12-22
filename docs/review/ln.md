# Review note: `ln`

Source: `src/ln.c` (152 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `target [linkname]` and `target... directory` forms are handled; a
  destination directory gets `basename(target)` appended.
- Existing destinations: a directory is an error; the same file is diagnosed;
  `-f` removes the destination first; `-i` asks before removing.
- `-s` creates symbolic links; `-L` resolves the target with `realpath()` before
  `linkat()`; default and `-P` link the symlink itself (documented).
- Errors set status 1 and other operands are still processed.

## Not verified

- Hard links across file systems (kernel returns `EXDEV`, diagnosed);
  filesystems without hard links.
