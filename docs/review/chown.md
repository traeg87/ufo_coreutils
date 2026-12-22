# Review note: `chown`

Source: `src/chown.c` (229 lines; rewritten walker ~295 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `walk` | `chown -R` on a very deep directory tree | No stack overflow | Fixed: iterative stack (enter/action items); children before directory; test `chown -R deep tree small stack` (600 levels, 64 KiB stack) |

## Checked and accepted

- `owner`, `owner:group`, `:group`, and `owner:` (login group) forms are
  parsed; names and numeric IDs are range checked.
- `-h` uses `lchown()`, `-H`/`-L`/`-P` are applied, and `(dev, ino)` tracking
  stops symlink cycles.
- Unprivileged callers clear setuid/setgid bits on regular files.
- Errors set status 1 and the walk continues.

## Not verified

- Root-only ownership changes; NSS lookups with duplicate names.
