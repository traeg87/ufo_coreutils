# Review note: `uniq`

Source: `src/uniq.c` (148 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-f` and `-s` are range checked; the key offset skips blank-separated fields
  and then characters, clamped to the line length.
- Adjacent lines are compared on the key only using length plus `memcmp()`;
  `-c`, `-d`, and `-u` filter the output; counts print as `%7llu `.
- Input and output may be the same file: input is copied to a `tmpfile()`
  first so it is not truncated.
- Lines use `getline()`; read/write/close errors set status 1.

## Not verified

- Multibyte meaning of `-s` characters (counted as bytes); very large files.
