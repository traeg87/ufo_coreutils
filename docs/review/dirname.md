# Review note: `dirname`

Source: `src/dirname.c` (57 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Trailing slashes are removed, the final component dropped, and remaining
  slashes trimmed; no slash yields `.`; all-slash input yields `/` (or `//`
  for exactly two leading slashes).
- Output uses heap storage; flush/error checked; usage errors exit 2.

## Not verified

- Platform-specific `//` network path handling.
