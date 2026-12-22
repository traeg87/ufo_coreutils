# Spec sheet: `arch`

- White-room sources: GNU coreutils manual (`arch`) and host `arch --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command. FreeBSD base does not provide `arch`; `uname -m` gives the same value there.
- Synopsis: `arch [OPTION]...`
- Options and operands: `--help`, `--version`; no short options; no operands.
- Behavior: print the machine hardware name from `uname(2)` (`uname -m`) followed by a newline. An extra operand or invalid option is an error with status 1.
- Exit status: 0 on success, 1 for usage or runtime errors.
- Limits and portability: uses `uname(2)` through the C library; dynamic buffers; no fixed path buffers.

## Black-room checks

Compared against host GNU `arch` with `tests/extra-diff.sh`. Diagnostics are not byte-compared; status and stdout are checked.
