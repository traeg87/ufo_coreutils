# Review note: `realpath`

Source: `src/realpath.c` (243 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `getcwd()` and link-target buffers grow dynamically with overflow guards.
- Component stack handling resolves `.` and `..` lexically; existing prefixes
  use `realpath()`; missing trailing components are appended only with `-E`
  (dangling symlinks are followed with a depth limit).
- Trailing slash on a non-directory result yields `ENOTDIR`.
- Output write errors exit 1; usage errors exit 2.

## Dangling link chains

- `expand_missing()` follows a dangling link chain with a loop, not
  recursion. It records the `(dev, ino)` of each followed link and returns
  `ELOOP` only when a link repeats, so a valid long chain succeeds. Tests:
  `realpath -E dangling link target`, `realpath -E long link chain`,
  `realpath -E self link loop`, and `realpath -E two-link loop`.

## Not verified

- Symlink chains near `SYMLOOP_MAX` on other platforms.
