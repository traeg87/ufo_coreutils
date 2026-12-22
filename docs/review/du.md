# Review note: `du`

Source: `src/du.c` (162 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Hard links are counted once per invocation through a dynamic `(dev, ino)`
  set; directories are tracked separately for cycle detection (`-L` loops stop).
- Blocks are summed in `unsigned long long` and converted to 1024-byte units
  for `-k` with rounding up.
- `-a`/`-s` are mutually exclusive; `-x` skips other file systems; `-H`/`-L`
  follow rules apply only at the top / all levels.
- Directory entries are collected with dynamic growth; the handle is closed
  before recursing.
- Unreadable directories are diagnosed and still counted; errors set status 1.
- Final flush/error checked.

## Recursion fix (later pass)

- `du_path()` is now iterative with an explicit directory stack and
  post-order totals. Test `du deep tree small stack` (600 levels, 64 KiB
  stack).

## Not verified

- Trees deeper than 250 levels (the suite limit); file systems where
  `st_blocks` is zero or unusual.
