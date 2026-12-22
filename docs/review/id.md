# Review note: `id`

Source: `src/id.c` (187 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- `-G`, `-g`, and `-u` are mutually exclusive; `-n` requires one of them; `-r`
  requires `-u`/`-g`/`-G` and selects the real ID.
- User operands are looked up with `getpwnam()` and produce a diagnostic with
  status 1 if unknown; numeric IDs are printed when no name exists.
- Group lists grow dynamically, remove duplicates, and come from
  `/etc/group` for named users or `getgroups()` for the current process.
- Default output prints `uid=`, `gid=`, optional `euid=`/`egid=`, and the
  `groups=` list in the POSIX format; final flush/error checked.

## Not verified

- NSS sources other than local files; supplementary groups changed by setuid
  programs.
