# Review note: `join`

Source: `src/join.c` (297 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Lines and fields are stored in dynamically grown arrays; fields are split on
  the `-t` delimiter or on blanks/tabs with leading blanks skipped.
- `-1`/`-2`/`-o` field numbers are parsed with `cu_parse_ll()` or overflow
  checked loops and must be positive.
- Field lists `0`, `1.n`, `2.n`, comma/blank separated, are parsed strictly.
- `-a`, `-v`, `-e`, `-o` combine per POSIX: unpaired lines print the join field
  followed by the remaining fields (or the requested output list); joined lines
  are suppressed when `-v` is present.
- Both inputs are streamed one line at a time. Only the current equal-key
  group from each file is held in memory, which is needed for the cross
  product and for unpaired-line output.
- Multiplicity of duplicate keys on either side is handled with full cross
  product; matching uses `strcoll()` in the current locale.
- Final flush/error checked.

## Open

- None.

## Not verified

- Locale collation beyond C/C.UTF-8; very large equal-key groups.
