# Review note: `paste`

Source: `src/paste.c` (177 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Delimiter lists decode `\n`, `\t`, `\\`, `\0` (empty delimiter), and fall
  back to the literal character, stored as heap strings.
- Parallel mode reads one line per open input with `getline()` and cycles the
  delimiter list; serial mode (`-s`) concatenates each file and cycles the
  list across lines.
- Missing files are diagnosed and skipped; read and write errors set status 1;
  final flush/error checked.

## Not verified

- Standard input given as `-` in several positions at once; inputs without a
  final newline (handled by `getline()` but not compared to host here).
