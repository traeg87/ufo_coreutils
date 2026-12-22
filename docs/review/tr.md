# Review note: `tr`

Source: `src/tr.c` (288 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Character sets are built dynamically: escapes (`\a \b \f \n \r \t \v \\`,
  octal `\nnn`), ranges (reversed ranges rejected), character classes,
  equivalence classes `[=c=]`, repeats `[c*n]`, and padding `[c*]`.
- Translation pads SET2 to SET1 length with the last character or the pad
  character; `-c` complements SET1; `-s` squeezes output characters from SET2
  after translation or from SET1/SET2 in delete/squeeze combinations.
- `-d`, `-s`, `-ds`, and translation forms are validated for operand count.
- Read and write errors set status 1; final flush/error checked.

## Not verified

- Multibyte characters in sets (sets are byte-based); locale-dependent classes
  beyond C/C.UTF-8.
