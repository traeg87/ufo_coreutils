# Review note: `mkfifo`

Source: `src/mkfifo.c` (41 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-m` parses modes with `cu_parse_mode()` and applies them with `chmod()`
  after creation.
- Missing operands and invalid modes exit 2; per-file errors set status 1.

## Not verified

- Filesystems that do not support FIFOs.
