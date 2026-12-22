# Review note: `wc`

Source: `src/wc.c` (230 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-c` alone on a regular file uses `fstat()` size and the current offset; other
  selections read the stream in one pass. `-m` decodes multibyte characters with
  `mbrtowc()` in `LC_CTYPE`, keeps incomplete trailing sequences in a small
  carry buffer, and counts invalid bytes as one character each.
- Lines, words, characters, and bytes use `unsigned long long`; column width is
  computed from the widest selected count.
- Missing/invalid options and extra operands are handled; failed opens set
  status 1 and are left out of the total row.
- Total row is printed only with more than one operand; final flush/error
  checked.

## Not verified

- Locales beyond C/C.UTF-8; files larger than 4 GiB on 32-bit `size_t` builds.
