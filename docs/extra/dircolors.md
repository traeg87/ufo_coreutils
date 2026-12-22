# Spec sheet: `dircolors`

- White-room sources: GNU coreutils manual (`dircolors`), host `dircolors --help` text, and the public default database output (`--print-database`). No reference source or tests were read.
- Profile: GNU profile command; also present in FreeBSD base.
- Synopsis: `dircolors [OPTION]... [FILE]`
- Options and operands: `-b`/`--sh`/`--bourne-shell`, `-c`/`--csh`/`--c-shell`, `-p`/`--print-database`, `--print-ls-colors`, `--help`, `--version`. At most one database FILE; no FILE uses the default database.
- Behavior: parse the database line by line. Comments start with `#` at line start or after whitespace. Map keywords `RESET`, `NORMAL`, `FILE`, `DIR`, `LINK`, `MULTIHARDLINK`, `FIFO`, `SOCK`, `DOOR`, `BLK`, `CHR`, `ORPHAN`, `MISSING`, `SETUID`, `SETGID`, `CAPABILITY`, `STICKY_OTHER_WRITABLE`, `OTHER_WRITABLE`, `STICKY`, `EXEC`, `LEFTCODE`, `RIGHTCODE`, and `ENDCODE` to their `LS_COLORS` keys. Extension entries starting with `.` get a leading `*`; entries starting with `*` are kept. `TERM` and `COLORTERM` patterns filter the entries that follow using shell glob matching. `COLOR`, `OPTIONS`, and `EIGHTBIT` lines are accepted and ignored. Print a shell assignment for `LS_COLORS` for Bourne shells or C shells; with no `-b`/`-c`, choose C shell when `SHELL` ends in `csh` or `tcsh`.
- Exit status: 0 on success, 1 on usage, open, or write errors.
- Limits and portability: uses POSIX `fnmatch`. The default database is built into the command.

## Black-room checks

`tests/extra-diff.sh` compares default `-b`, `-c`, custom databases, and `-p` output with GNU `dircolors`. `docs/extra/DIFFERENTIAL.md` records the results. Diagnostics are not byte-compared.
