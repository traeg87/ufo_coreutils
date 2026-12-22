# Review note: `mkdir`

Source: `src/mkdir.c` (91 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-p` walks the path component by component on a heap copy, tolerates existing
  directories, and rejects existing non-directories.
- `-m` accepts octal and symbolic modes through `cu_parse_mode()`; the final
  mode is applied explicitly with `chmod()` so the umask does not change it.
- Invalid modes and missing operands exit 2; per-operand errors set status 1.

## Not verified

- Intermediate directory permissions under unusual umask values; sticky
  directories.
