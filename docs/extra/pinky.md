# Spec sheet: `pinky`

- White-room sources: GNU coreutils manual (`pinky`) and host `pinky --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base.
- Synopsis: `pinky [OPTION]... [USER]...`
- Options and operands: short format is default; `-s` selects it. `-f` omits column headings, `-w` omits full names, `-i` omits names and remote hosts, and `-q` omits names, hosts, and idle time. Long format uses `-l`, with `-b` omitting directory and shell, `-h` omitting project information, and `-p` omitting plan information. `--lookup` is accepted. User operands filter short output or select users for long output.
- Behavior: short format reads login records from utmp and prints login, full name, tty with state, idle time, login time, and remote host. Long format prints account details for each named user and a blank line after each user. Long format requires at least one user name.
- Exit status: 0 on success, 1 on usage or lookup errors.
- Limits and portability: reads utmpx where available, otherwise `/var/run/utmp`. Hosts where GNU pinky merges systemd login records can show extra seat entries that this tool does not read. `--lookup` accepts the option but does not perform DNS canonicalization.

## Black-room checks

Compared against host GNU `pinky` with `tests/extra-diff.sh` for long output and header-only user filtering. Short output is compared for the utmp records this tool reads; systemd-only seat entries are a known platform difference.
