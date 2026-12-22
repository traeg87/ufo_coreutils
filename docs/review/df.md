# Review note: `df`

Source: `src/df.c` (203 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Mount table lines are read with `getline()`; `\ooo` escapes in device and
  mount-point fields are decoded before use.
- `statvfs()` errors set status 1; capacity percentage is rounded up and prints
  `-` when used+available is zero.
- `-k`, `-P`, and `-t` select units and layout; `-P` prints the portable header.
- Duplicate devices are suppressed for the no-operand listing; operand errors
  are diagnosed and status 1 is returned.
- Final flush/error checked.

## Open

- Only `/etc/mtab` and `/proc/self/mounts` are consulted.

## Not verified

- Mount points with names containing blanks/newlines beyond octal escapes;
  `statvfs` values that overflow 512-byte block sums.
