# Review note: `sort`

Source: `src/sort.c` (540 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Key parser range-checks field and character positions against `LLONG_MAX`.
- `-n` parses only the POSIX numeric field form into `long double`; overflow
  saturates in `strtold` without undefined behavior.
- `-c`/`-C` reject `-o` and multiple files; `-c -u` treats duplicate keys as
  disorder.
- `-m` streams with one open file per input and reads all input before opening
  `-o` when the output is also an input.
- `-c`/`-C` stream the input and keep only the previous line.
- Input larger than 32 MiB (or `CU_SORT_MEM` bytes) is sorted in chunks and
  written to temporary files in `TMPDIR`, then merged in streaming passes of at
  most 64 files. Temporary files are removed on success and on error.
- Memory is grown with checked reallocation; lines are read with `getline()`.
- Final write errors on stdout and `-o` are checked.

## Open

- None.

## Not verified

- Locale collation beyond C/C.UTF-8; multi-GiB inputs with many merge passes.
