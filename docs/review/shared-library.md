# Review note: shared library (Group E)

Sources: `include/cu.h`, `lib/cu.c` (185 lines), `lib/mode.c` (156 lines),
`lib/signals.c` (119 lines); `compat/` only builds against the alternate
alibc library and is not part of the default toolset.

Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- **Allocation wrappers.** `cu_xmalloc`, `cu_xcalloc`, `cu_xrealloc` never
  return NULL; zero sizes map to one byte; `cu_xstrndup` adds one byte for
  the terminator. Callers still do their own multiplication overflow checks
  where sizes come from arithmetic (for example `tail`/`head` ring limits and
  `du`/`ls` counters).
- **I/O loops.** `cu_write_all` and `cu_read_all` retry `EINTR`, handle short
  counts, and report `-1` with `errno` intact. `cu_slurp_fd` doubles its
  buffer and checks `cap > (SIZE_MAX - 1) / 2` before the doubling; it returns
  `NULL` with `ENOMEM` on overflow. The helper has no utility callers yet.
- **Numeric parsing.** `cu_parse_ll` rejects empty strings, signs without
  digits, non-digits, and `ERANGE`, and requires the whole string to be
  consumed.
- **Mode parsing.** `cu_parse_mode` handles octal (1–4 digits) and symbolic
  clauses, `X`, `s`/`t`, `u`/`g`/`o` copies, sets `=` under umask when `who` is
  omitted, rejects empty clauses and bad characters. `cu_mode_string` writes
  an 11-byte string with setuid/setgid/sticky markers.
- **Signal table.** Entries are guarded with `#ifdef`, lookup is
  case-insensitive with an optional `SIG` prefix, and unknown names return
  `-1`. `kill -l` and `timeout -s` use the same table.
- **Error helper.** `cu_error` writes the invoked name, message, and optional
  `strerror()` text to standard error and exits only when the status is
  nonzero; utilities call it with status 0 for per-file diagnostics.
- **User/group fallback.** `cu_uid_name`/`cu_gid_name` return a newly
  allocated passwd/group name or decimal string. Callers free the result.
- **Option parsing.** Utilities use POSIX `getopt()` with option strings
  matching their manuals; no GNU long options.

## Notes

- None.

## Open

- None.

## Not verified

- `compat/alibc_compat.*` was built and tested with the local alibc library
  build (`build-alibc.sh`) but not with other alternate libcs.
