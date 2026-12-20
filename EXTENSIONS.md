# Extensions policy and backlog

Version 1.0 implements POSIX.1-2024 (Issue 8) behavior only. GNU extensions and
other non-POSIX features are out of scope for 1.0 and must not change POSIX
behavior when added later.

## Current extra behavior

These forms are outside the strict POSIX base options or are XSI/legacy forms.
They are documented in `docs/DECISIONS.md` and the per-utility checklists:

- `echo` interprets XSI backslash escapes.
- `od` accepts the XSI legacy flags (`-b -c -d -o -s -x`, `-a -f -i -l`) and the
  XSI `[+]offset[.][b]` operand, plus `-w width`.
- `ls` accepts `-a`/`-A` and the POSIX options listed in its checklist; GNU-only
  long options and `--color` are not implemented.
- `ln -i` is accepted as a small compatibility extension; POSIX only requires
  `-f -s -L -P`.
- `touch -d` accepts the POSIX.1-2024 ISO 8601 complete form.
- Table output details that POSIX leaves implementation-defined (for example
  `od -f` formatting and `stty -g` token format) follow `docs/DECISIONS.md`.

## Not implemented (backlog for after 1.0)

- `--help`, `--version`, long options, and `--`-terminated long forms.
- `--color`, file-type colors, and quoting styles.
- GNU-only utilities listed in `PLAN.md` section 3 (for example `arch`, `base64`,
  `env -u`, `install`, `md5sum`, `mktemp`, `numfmt`, `seq`, `sha*sum`, `stat`,
  `tac`, `truncate`, `yes`).
- GNU extensions to in-scope utilities such as `date -d`, `ls --full-time`,
  `sort -V`, `uniq -i/-D`, `split -n`, and `cp --parents`.
- Any extension must be opt-in, documented here and in the utility manual page,
  and covered by a test that does not replace the POSIX behavior tests.
