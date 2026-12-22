# Design decisions

These choices follow POSIX.1-2024 or are implementation-defined behavior that
POSIX leaves open. Where a choice affects observable output, it is listed here.

- **Option parsing.** Options use POSIX `getopt` and stop at the first operand.
  Options placed after operands are treated as operands, as allowed for utilities
  whose synopsis lists options first.
- **Diagnostics.** Messages are our own wording, prefixed with the invoked command
  name, and go to standard error. POSIX does not require specific wording.
- **`du` units.** The default is 512-byte blocks, as POSIX requires; `-k` selects
  1024-byte blocks.
- **`ls -l` total line.** A `total` line is printed before directory contents.
  The total counts 512-byte blocks, or 1024-byte blocks with `-k`.
- **`ls` device numbers.** Linux uses `major()`/`minor()` from
  `<sys/sysmacros.h>`. BSD and macOS builds decode `dev_t` with the platform's
  documented bit layout in `src/ls.c`, because those systems hide `major()` and
  `minor()` under strict POSIX feature macros.
- **`ls` column layout.** Display width is calculated with `mbrtowc()` and
  `wcwidth()` in the current locale. `COLUMNS`, then an `ioctl(TIOCGWINSZ)` terminal
  width (when available), then 80 columns set the layout width. Default output is
  single-column when stdout is not a terminal and column layout on a terminal.
- **`csplit` `%BRE%`.** Text before the split point is discarded, matching observed
  common practice. Pattern delimiters inside a BRE can be escaped with a backslash.
- **`csplit` repeat operands.** A repeat count is a separate operand, e.g. `10 {2}`
  or `10 {*}`; attached forms such as `10{2}` are rejected.
- **`echo` escapes.** The XSI backslash escapes are interpreted
  (`\a \b \c \f \n \r \t \v \\ \0nnn`). `\c` stops output, including the trailing
  newline.
- **`dd` conversions.** `conv=ascii`, `ebcdic` and `ibm` use static 256-byte
  code-page tables (IBM code page 037 for `ebcdic`/`ascii`, 500 for `ibm`).
  Statistics text is close to common practice but not guaranteed byte-identical.
- **`df` output.** `-P` prints the portable one-line format with total, used,
  available, capacity and mount point. Without `-P`, the traditional output adds a
  free-inode column; `-t` also adds a total-space column. Mount information comes
  from `/etc/mtab`, then `/proc/self/mounts`; `statvfs` supplies the figures.
- **`nl` blank lines.** With `-b a -l num`, only every `num`-th consecutive blank
  line is numbered. Unnumbered lines are padded with blanks to the width plus the
  separator length.
- **`od` offset and output.** The XSI `[+]offset[.][b]` operand is accepted when no
  `-A`, `-j`, `-N`, `-t` or `-v` option is present and the operand rules match POSIX:
  octal bytes by default, decimal with `.`, and 512-byte blocks with `b`. Dumping
  starts at that offset and addresses begin there, as with `-j`. Common POSIX type
  strings and legacy `-bcdosx` flags are implemented; float formatting and octal
  output for high bytes in `-a` are implementation formatting choices.
- **`stdbuf` under ASan.** The preload library is built without sanitizer flags so unsanitized commands can load it. In ASan builds, `stdbuf` adds `verify_asan_link_order=0` to `ASAN_OPTIONS` so sanitized commands also accept the preloaded library.
- **`ptx` narrow widths.** When context does not fit, the tool wraps context at word boundaries into tail, before, key/after, and head fields, and adds the `-F` flag string to truncated fields. `-G` uses traditional field capacities while keeping the flag text. One edge remains: with `-A` at a large width, a multi-word head whose first word is dropped can differ. This is recorded in `docs/extra/DIFFERENTIAL.md`.
- **`pr` tabs.** `-e` expands the named input tab character at the requested gap.
  `-i` converts runs of spaces in the input line to the named output tab character
  where a tab stop is reached.
- **`printf`.** `%b` supports `\0nnn` with up to three octal digits after the zero;
  numeric arguments accept `'c`/`"c` character constants; unsupported length
  modifiers are ignored.
- **`sort -m`.** Sorted inputs are merged with a streaming k-way selection loop.
  If the output file is also an input file, the implementation reads all input
  before opening the output.
- **Symlink defaults for recursive metadata utilities.** `chgrp` and `chown`
  choose `-P` when `-R` is given without `-H`/`-L`/`-P` (change the link itself).
  Directory cycle detection tracks visited `(device, inode)` pairs.
- **`ln` default symlink mode.** Without `-L` or `-P`, a hard link is made to the
  symbolic link itself (`-P`). `-L` resolves the source before linking.
- **`tail -f` on non-regular input.** For a pipe or FIFO, `tail -f` prints the
  selected tail and exits at end-of-file instead of polling forever. Regular files
  are polled for growth and truncation.
- **`touch -d`.** The ISO 8601 complete form required by POSIX.1-2024 is accepted:
  `YYYY-MM-DD[T ]hh:mm:ss[.frac|,frac][Z]`. Only local time and `Z` are accepted as
  timezone markers, as POSIX allows.
- **`stty -g`.** The query output uses this implementation's own
  whitespace-separated token format. It round-trips through this `stty`.
  Settings can be split across separate operands (for example `stty min 1 time 0`)
  or grouped in one operand. Combination tokens (`sane`, `raw`, `cooked`, `evenp`,
  `oddp`, `parity`, `ek`) are supported; optional platform control characters
  appear only when the platform defines them.
- **`timeout`.** On timeout without `-p`, the exit status is 124 as POSIX requires,
  even if the selected signal was SIGKILL. Without a timeout, and on timeout with
  `-p`, a child killed by a signal makes `timeout` terminate itself with the same
  signal (core dumps disabled), as POSIX requires.
- **`who`.** Entries come from the `utmpx` database. Alternate files use
  `utmpxname()` where configure finds it. Idle time is derived from the access time
  of `/dev/<line>`. Where strict POSIX headers hide `ut_exit` or `ut_host` (macOS
  and FreeBSD for `ut_exit`, FreeBSD for `ut_host`), those fields are omitted.
- **`uniq`.** Only the POSIX.1-2024 options are implemented (`-c -d -u -f -s`).
  `-i` and `-D` are GNU extensions and are not part of this toolset.
- **XSI-only forms.** The XSI forms documented in the utility checklists are
  supported, including `od` legacy flags and offset operand, and `echo` backslash
  escapes. They remain optional features that a future POSIX issue may remove.
- **Portability probes.** `configure` chooses `_POSIX_C_SOURCE=202405L` when
  headers accept it, otherwise `200809L`; `_XOPEN_SOURCE=800` then `700` for
  `realpath`/`sync` visibility; and enables `_FILE_OFFSET_BITS=64` when supported.
  `_GNU_SOURCE` is never defined.
