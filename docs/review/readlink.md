# Review note: `readlink`

Source: `src/readlink.c` (58 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- The link buffer doubles until `readlink()` reports a short count, with an
  overflow guard; no fixed path limit.
- Output uses `cu_write_all()`; the optional newline is printed only on
  success. Errors exit 1, usage errors exit 2.
- `-n` suppresses the trailing newline.

## Not verified

- Links whose target length is close to `SIZE_MAX` (would hit ENOMEM first).
