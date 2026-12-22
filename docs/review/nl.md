# Review note: `nl`

Source: `src/nl.c` (195 lines, rewrite ~215 lines). Reviewed: 2026-12-21.

## Findings

| # | Location | Trigger | Expected | Status |
| --- | --- | --- | --- | --- |
| 1 | `main`, numbering loop | `-i` or `-v` values that make the next number overflow `long long` | Diagnose overflow, stop numbering, exit 1 (as host GNU `nl` does) | Fixed: overflow check before `num += incr`; test `nl increment overflow` |

## Checked and accepted

- Section delimiters are built from the `-d` string (default `\\:`); header,
  body, and footer lines switch sections and reset the number unless `-p`.
- `-b`, `-h`, `-f` types `a`, `t`, `n`, and `pREGEX` are parsed; regex
  compilation errors exit 2.
- `-l` groups consecutive blank body lines and numbers every Nth one;
  unnumbered lines are padded to width plus separator length.
- `-n ln|rn|rz`, `-w` width (range checked), `-s` separator, `-v` start, and
  `-i` increment are applied; lines use `getline()`.
- Write and read errors set status 1; final flush/error checked.

## Not verified

- Multibyte column width for width padding (numbers are ASCII); locale collation
  does not apply.
