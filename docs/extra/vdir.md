# Spec sheet: `vdir`

- White-room sources: GNU coreutils manual (`vdir`, `ls`) and host `vdir --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command.
- Synopsis: `vdir [OPTION]... [FILE]...`
- Options and operands: same option set as this project's `ls` (short and long forms). Default output is the long format (`-l`). An explicit format option, such as `-1`, `-C`, `-x`, or `-m`, overrides the default. Operands are files or directories; no operand means the current directory.
- Behavior: list directory entries and file information using the shared `ls` implementation, with long format as the default.
- Exit status: 0 on success, 1 on runtime errors, 2 for usage errors, matching `ls` in this project.
- Limits and portability: shares `ls` limits and dynamic buffers; no fixed path buffers.

## Black-room checks

Compared against host GNU `vdir` with `tests/extra-diff.sh` for deterministic layouts. Long-format differences follow the `ls` triage.
