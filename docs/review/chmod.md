# Review note: `chmod`

Source: `src/chmod.c` (117 lines; rewritten walker ~180 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `walk` | `chmod -R` on a very deep directory tree | No stack overflow | Fixed: iterative depth-first stack; children before directory, readdir order; test `chmod -R deep tree small stack` (600 levels, 64 KiB stack) |

## Checked and accepted

- Mode spec is parsed once before any file is touched, so an invalid mode
  fails with status 2 and no side effects.
- `-R` uses `lstat()`; symlinks inside a tree are not followed, while a
  top-level symlink is applied through `stat()`/`chmod()`.
- `cu_parse_mode()` handles octal modes and symbolic clauses, `X`, `s`/`t`,
  omitted `who` with umask, and rejects bad syntax.
- Errors set status 1 and the walk continues with other entries.

## Not verified

- Setuid/setgid clearing by the kernel for non-root callers; ACL-protected
  directories.
