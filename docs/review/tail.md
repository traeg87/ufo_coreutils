# Review note: `tail`

Source: `src/tail.c` (417 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `line_start` (regular file, `-n` without `+`) | `-n` equal to `LLONG_MAX` | No signed overflow in `n + 1`; output the whole file | Fixed: clamp `want` at `LLONG_MAX`; test `tail huge -n` |
| 2 | `main` (`-c +N`, regular file) | `N` near `LLONG_MAX` | No `off_t` cast overflow before clamping to file size | Fixed: compare as unsigned before converting; test `tail huge -c +` |

## Checked and accepted

- `-n`/`-c` parse `+`, `-`, and plain forms with `cu_parse_ll()` and reject
  negatives.
- Regular files use `pread()` backwards/forwards scans with 64 KiB chunks;
  non-regular inputs use the line ring or byte ring with `SIZE_MAX` clamping.
- `-r` rejects `-c`, reverses line order, and handles `+` mode.
- `-f` on pipes/FIFOs exits at EOF; regular files are polled for growth and
  truncation.
- All writes go through `cu_write_all()`; read/write errors set status 1.

## Open

- `-f` on a regular file follows the descriptor and does not track
  rotation/deletion (POSIX `-f` only requires appending data).

## Not verified

- FIFO/pipe behaviour under concurrent writers; signal cleanup during `-f`.
