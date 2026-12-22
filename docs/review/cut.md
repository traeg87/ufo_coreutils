# Review note: `cut`

Source: `src/cut.c` (250 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Lists are parsed with overflow checks against `LLONG_MAX`, sorted, and
  merged when overlapping or adjacent; open-ended `N-` and `-N` ranges work.
- `-d` must be one character and is rejected outside `-f`; `-s` suppresses
  lines without the delimiter; lines without the delimiter pass through in
  field mode when not suppressed.
- `-b -n` decodes multibyte characters with `mbrtowc()` and keeps characters
  whole.
- Lines use `getline()`; read, open, and final write/flush errors set status 1.

## Character positions

- `-c` counts multibyte characters in `LC_CTYPE` (invalid bytes count as one
  character each), matching POSIX; `-b` counts bytes, and `-b -n` keeps
  multibyte characters whole. Tests: `cut -c UTF-8 character` and `cut -c UTF-8
  second`.

## Not verified

- Locales where character width or collation affects the list; very long
  lists.
