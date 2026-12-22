# Review notes index

Notes from the review described in `docs/REVIEW-PLAN.md`. One note per utility
(66 POSIX utilities plus `[`), and one for the shared library.

Status: all 67 utilities have a review note. Each note lists confirmed bugs
with their fix, accepted behavior, open items, and what was not verified.

## Groups A-D

- Group A: `ls` `sort` `cp` `mv` `dd` `stty` `date` `pr` `od` `expr` `test`
  `[` `csplit` `tail` `split` `join` `df` `du` `who`
- Group B: `chmod` `chown` `chgrp` `ln` `rm` `rmdir` `mkdir` `touch` `mkfifo`
  `link` `unlink` `readlink` `realpath` `pathchk` `basename` `dirname` `pwd`
- Group C: `cat` `head` `wc` `cut` `paste` `comm` `uniq` `fold` `expand`
  `unexpand` `tr` `nl` `cmp` `cksum` `echo` `printf` `tsort` `env` `timeout`
- Group D: `id` `logname` `tty` `kill` `nice` `nohup` `sleep` `uname` `true`
  `false` `sync` `tee`
- Group E: `shared-library.md`

## Confirmed bugs fixed during the review

| Utility | Bug |
| --- | --- |
| `ls` | `COLUMNS` parsed with `atoi()` (undefined overflow) → `strtol()` with range check |
| `ls`, `cp`, `mv`, `du`, `chmod`, `chgrp`, `chown`, `rm` | Recursive directory walkers could exhaust the stack on deep trees → iterative explicit stacks |
| `mv` | Cross-file-system move of a symlink/FIFO over an existing destination failed → destination removed before copy |
| `tail` | `-n LLONG_MAX` signed overflow; `-c +N` cast to `off_t` before clamping |
| `test`/`[` | `-t` cast an out-of-range descriptor to `int` → range check returns false |
| `stty` | `-a` and `-g` together were not rejected |
| `date` | A format expanding to an empty string could loop growing the buffer |
| `printf` | `%c` with an empty or missing argument printed nothing instead of NUL |
| `nl` | `-i`/`-v` number overflow was undefined → diagnosed like host `nl` |

### Follow-up fixes for open items

| Utility | Item |
| --- | --- |
| `realpath` | `-E` dangling link expansion used recursion and a fixed 40-link cap → iterative loop with `(dev, ino)` cycle detection, so only real loops return `ELOOP` |
| `cut` | `-c` counted bytes → counts multibyte characters in `LC_CTYPE` |
| `sleep` | Sum of operands could overflow `time_t` → checked and rejected |
| `tsort` | O(V^2) ready-node scan → min-heap, same output order |
| `lib/cu.c` | `cu_slurp_fd` buffer doubling had no overflow guard → `ENOMEM` |

Regression tests are in `tests/run.sh` (review fixes) and `tests/edge.sh`
(deep trees with a 64 KiB stack limit).

## Remaining open items

- None.

## Known limits (not bugs)

- None. `sort` spills sorted chunks to temporary files and merges them when
  input exceeds its memory limit. `join` and `csplit` stream their input.
  `cu_uid_name`/`cu_gid_name` return malloc'd strings that the caller frees.
