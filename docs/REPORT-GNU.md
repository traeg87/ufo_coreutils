# GNU profile report

This report covers the built GNU profile (`./configure --profile=gnu`, the
default).

## Program coverage

- GNU coreutils names: 108 of 108 present.
- BSD extras: 9 present (`col`, `colcrt`, `colrm`, `column`, `hexdump`, `look`,
  `rev`, `ul`, `wall`).
- Total programs installed: 117, plus 117 manual pages and checklists.
- Shared long-option parser: 905 known long options.
- Remaining long-option gaps against host GNU help text: 0 missing. See
  `docs/DROPIN-MANIFEST.md`.

## Test results on Fedora Linux

- `tests/run.sh`: 440 passed.
- `tests/edge.sh`: 90 passed, including Phase 4 large-file, pipe, broken-output, permission, and interrupted-read cases.
- `tests/fuzz.sh`: 434 passed.
- `tests/extra.sh`: 105 passed.
- `tests/differential.sh`: 129 passed.
- `tests/extra-diff.sh`: 297 passed, 5 skipped (`hostname`, host reference is
  inetutils, not GNU coreutils).
- `tests/dropin.sh`: 348 passed.
- `tests/profile.sh`: 4 passed.
- `tests/traceability.sh`: 117 utilities, 585 rows, 0 failures.
- `tests/package.sh`: 355 checks passed for installed programs, the `[` alias,
  `libstdbuf.so`, manual pages, and stale-file checks.
- ASan/UBSan/leak run: `tests/run.sh`, `tests/edge.sh`, `tests/fuzz.sh`, and
  `tests/extra.sh` pass. Sanitized `stdbuf` works with both our utilities and
  host commands because the preload library is built without sanitizer flags
  and `stdbuf` sets `verify_asan_link_order=0` when the build uses ASan.

## Performance

`tests/bench.py 32` on the same host is recorded in `docs/PERFORMANCE.md`.
Measured streaming paths (`cat`, `wc`, `head`, `tail`, `cp`, `split`) are within
about 2x of GNU. `sort` on 200k lines is 1.72x after the plain-compare fast
path; a repeat run measured 1.83x.

## Known gaps before a full drop-in claim

- Long-option names are complete (905 known, 0 missing), but some advanced
  option behaviors and edge cases are still limited.
- Some diagnostics differ in wording.
- Rare `dd` statistics timing values and `od -t f8` partial subnormal precision
  differ.
- `ptx` narrow-width wrapping now matches GNU in differential cases; one `-A`
  multi-word head edge at large widths remains recorded in
  `docs/extra/DIFFERENTIAL.md`.
- Some advanced BSD-extra and sanitizer/root-only paths remain outside the local
  test environment.
- BSD profile behavior is checked on Linux build switches, not yet on FreeBSD,
  NetBSD, OpenBSD, and macOS hosts in this run.

Level reached: package layout, option-name manifest, and local profile tests are
complete. The GNU profile is drop-in for the measured local paths and package
layout. A full cross-platform drop-in claim waits on external BSD/macOS host
runs and the accepted differences listed in `docs/extra/DIFFERENTIAL.md`.
