# Review note: `ls`

Source: `src/ls.c` (606 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `print_list`, `COLUMNS` handling | `COLUMNS` is a huge or non-numeric value | Ignore the bad value and use the default width; no undefined `atoi()` overflow | Fixed: `strtol()` with range check; test `ls huge COLUMNS`, `ls bad COLUMNS` |
| 2 | `list_dir` recursion with `-R` | Very deep directory tree with a small stack | No stack overflow on legal input | Fixed: iterative directory stack; ancestor cycle tracking per frame; test `ls -R deep tree small stack` (600 levels, 64 KiB stack) |

## Checked and accepted

- Dynamic growth for entries, subdirectory queue, and ancestor stack; no fixed
  path or name buffers.
- Cycle detection uses `(st_dev, st_ino)` on every listed directory.
- Symlink targets read with a growing buffer; readlink errors are not fatal.
- `-q`, `-F`, `-p`, `-i`, `-s`, `-k`, `-t`, `-S`, `-r`, `-f`, `-d`, `-l`,
  `-n`, `-g`, `-o`, `-C`, `-x`, `-m`, `-1`, `-A` reviewed against the checklist.
- Final `fflush`/`ferror` checked; exit status set on any stat/readdir error.

## Not verified

- Column layout on very narrow terminals and locale-dependent widths beyond
  C/C.UTF-8.
