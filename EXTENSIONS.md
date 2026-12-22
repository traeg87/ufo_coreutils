# Extensions policy and backlog

Version 1.0 implements POSIX.1-2024 (Issue 8) behavior only. GNU extensions and
other non-POSIX features are out of scope for 1.0 and must not change POSIX
behavior when added later. The default `posix` profile builds only the
POSIX utilities and accepts only POSIX options. The optional `gnu` and `bsd`
profiles add the extensions listed below.

## Current extra behavior

These forms are outside the strict POSIX base options or are XSI/legacy forms.
They are documented in `docs/DECISIONS.md` and the per-utility checklists:

- `echo` interprets XSI backslash escapes.
- `od` accepts the XSI legacy flags (`-b -c -d -o -s -x`, `-a -f -i -l`) and the
  XSI `[+]offset[.][b]` operand, plus `-w width`.
- `ls` accepts `-a`/`-A`, `--color`, `LS_COLORS`, `QUOTING_STYLE`, and the long
  options recorded in `docs/DROPIN-MANIFEST.md`.
- `ln -i` is accepted as a small compatibility extension; POSIX only requires
  `-f -s -L -P`.
- `touch -d` accepts the POSIX.1-2024 ISO 8601 complete form.
- GNU-compatible extensions include `date -d`, `sort -V`, `uniq -i/-D`, `split
  -n`, and `cp --parents`.
- GNU-only utilities (`arch`, `base32`, `base64`, `b2sum`, `numfmt`, `shred`,
  `shuf`, `tac`, `dir`, `vdir`, `factor`, `hostid`, `pinky`, `basenc`, `chcon`,
  `runcon`, `dircolors`, `ptx`) and BSD extras (`col`, `colcrt`, `colrm`,
  `column`, `hexdump`, `look`, `rev`, `ul`, `wall`) are implemented under the
  GNU and BSD profiles.
- Long options and `--help`/`--version` are handled by the shared long-option
  parser; the manifest covers 905 known options with 0 missing.
- Table output details that POSIX leaves implementation-defined (for example
  `od -f` formatting and `stty -g` token format) follow `docs/DECISIONS.md`.

## Not implemented

Remaining gaps are tracked in `docs/PLAN-DROPIN.md` and
`docs/extra/DIFFERENTIAL.md`. Accepted limits include `ptx` narrow-width
wrapping, advanced all-option combinations, and external BSD/macOS host runs.
Utilities outside the GNU coreutils and BSD extra sets are not part of this
project. Any new extension must be opt-in, documented here and in the utility
manual page, and covered by a test that does not replace the POSIX behavior
tests.
