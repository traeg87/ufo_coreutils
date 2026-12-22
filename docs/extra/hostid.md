# Spec sheet: `hostid`

- White-room sources: GNU coreutils manual (`hostid`) and host `hostid --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base with the same purpose.
- Synopsis: `hostid [OPTION]...`
- Options and operands: `--help`, `--version`; no short options; no operands.
- Behavior: print the numeric host identifier from `gethostid(3)` as eight lowercase hexadecimal digits followed by a newline. An extra operand or invalid option is an error with status 1.
- Exit status: 0 on success, 1 for usage or runtime errors.
- Limits and portability: uses the C library `gethostid(3)`; no platform-specific parsing.

## Black-room checks

Compared against host GNU `hostid` with `tests/extra-diff.sh`. Diagnostics are not byte-compared; status and stdout are checked.
