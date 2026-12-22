# Review note: `date`

Source: `src/date.c` (164 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `print_format` | A format that `strftime()` expands to an empty string (returns 0) | Print an empty line instead of looping and growing the buffer without bound | Fixed: a size guard treats a second zero return as empty output |
| 2 | `parse_setdate`, `parse_date_expr` | A valid time whose value is -1 (1969-12-31 23:59:59 UTC) | Accept it; reject only when `mktime()` sets an error | Fixed: `mktime_ok()` checks `errno` after `mktime()` |

## Checked and accepted

- `mmddhhmm[cc]yy[.ss]` parsing checks month/day ranges, leap years, hour/min
  ranges, and two-digit-year pivot; `setdate` failures exit 1.
- `-u` sets `TZ=UTC0`; `localtime()` failure is diagnosed.
- Format syntax is passed to `strftime()` only; no custom formatter limits.

## Open

- None.

## Not verified

- Root-only clock setting and timezone jumps; locale `%c`/`%x` fields beyond
  C/C.UTF-8.
