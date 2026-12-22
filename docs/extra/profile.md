# Profile behavior specification

The build profile is selected with `./configure --profile=posix` (default),
`./configure --profile=gnu`, or `./configure --profile=bsd`. The profiles use
the same source files. Profile differences live in small, named branches.

## Block size environment

`ls`, `du`, and `df` read `LS_BLOCK_SIZE`, `DU_BLOCK_SIZE`, or `DF_BLOCK_SIZE`
first, then `BLOCK_SIZE`, then `BLOCKSIZE`. Values accept suffixes such as
`512`, `1K`, `1KB`, `1KiB`, `1M`, `1MiB`, `G`, and `T`. The `-k` option forces
1024-byte blocks. The GNU profile uses 1024-byte blocks by default. The BSD
profile uses 512-byte blocks by default. `POSIXLY_CORRECT` selects 512-byte
blocks when no environment value or `-k` is present.

## Quoting style

`ls` reads `QUOTING_STYLE`. Supported values are `literal`, `shell`,
`shell-always`, `shell-escape`, `shell-escape-always`, `c`, `escape`, `locale`,
and `clocale`. The default stays literal for non-terminal output. `-q` still
replaces non-printable bytes with `?`.

## GNU profile

- Option parsing permutes options after operands unless `POSIXLY_CORRECT` is set.
- `stat -c FORMAT` prints a GNU format string.
- `stat -f` prints file-system status.
- `ls -l` shows the Linux SELinux `.` or ACL `+` mode marker when present.
- Long options are accepted by the shared parser.

## BSD profile

- Option parsing stops at the first operand, as in POSIX and BSD utilities.
- `stat -f FORMAT` prints a BSD format string. Supported specifiers include
  `%z` size, `%N` name, `%L` mode text, `%p` octal mode, `%l` link count,
  `%Su` user, `%Sg` group, and `%Sm`, `%Sa`, `%Sc` time text.
- `stat` also accepts `-l` (long line), `-n` (no final newline), `-q` (quiet),
  `-r` (raw fields), `-s` (shell `name=value`), `-t` (strftime timestamp
  format), and `-x` (verbose GNU-like output). With no option, `stat` prints
  the FreeBSD default field line with quoted timestamps. It supports `%r`
  device number, `%k` block size, `%SB` birth time, and `%#Xf` file flags.
- `ls -l` omits the Linux SELinux `.` marker. It keeps the ACL `+` marker.
- Long options and `--help`/`--version` still work.

## POSIX profile

- Only the 66 POSIX.1-2024 utilities are built, plus the `[` alias (67
  commands). GNU-only tools, BSD extras, and the shared non-POSIX utilities
  are not built.
- Each utility accepts only its POSIX options. Long options, `--help`, and
  `--version` are rejected. GNU and BSD extension options are rejected.
- Option parsing stops at the first operand.
- `ls`, `du`, and `df` use 512-byte blocks by default.
- `ls -l` omits the Linux SELinux `.` marker and ignores `QUOTING_STYLE`.
- `stty`, `kill`, `pr`, and `dd` reject their non-POSIX options and operands.

## Verification

`tests/profile.sh` runs in each profile and checks the profile name and the
profile-specific `stat`, `ls`, option-order, and POSIX-option behavior.
`tests/dropin.sh` runs in the GNU and BSD profiles and checks the option-order
difference.

## Limits

BSD `stat` default output and `-t` time formatting are implemented. On Linux,
file flags read as 0, and `%SB` birth time is a placeholder because Linux does
not expose it here.
