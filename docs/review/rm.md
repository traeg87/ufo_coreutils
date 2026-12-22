# Review note: `rm`

Source: `src/rm.c` (150 lines; rewritten ~260 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `remove_entry` | `rm -r` on a very deep directory tree | No stack overflow | Fixed: iterative directory stack; children in readdir order, then `rmdir`; test `rm -rf deep tree small stack` (600 levels, 64 KiB stack) |

## Checked and accepted

- `remove_nondir` honors `-f` (missing files silent) and `-i` (prompt).
- Directory descent prompts only when the directory has entries; a declined
  prompt leaves the tree untouched and returns status 0.
- Refuses `.`, `..`, and `/` even with `-rf`.
- Open/read/rmdir failures set status 1; a failed child blocks `rmdir` of its
  parent and propagates the failure.
- `-f` and `-i` override each other in order, as usual.

## Not verified

- Write-protected files with `-i` on a terminal; immutable/append-only flags
  (not in POSIX scope).
