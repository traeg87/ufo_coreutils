# Spec sheet: `dir`

- White-room sources: GNU coreutils manual (`dir`, `ls`) and host `dir --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command.
- Synopsis: `dir [OPTION]... [FILE]...`
- Options and operands: same option set as this project's `ls` (short and long forms). Default output is vertical columns (`-C`). An explicit format option, such as `-1`, `-l`, `-C`, `-x`, or `-m`, overrides the default. Operands are files or directories; no operand means the current directory.
- Behavior: list directory entries and file information using the shared `ls` implementation, with column layout as the default.
- Exit status: 0 on success, 1 on runtime errors, 2 for usage errors, matching `ls` in this project.
- Limits and portability: shares `ls` limits and dynamic buffers; no fixed path buffers.

## Black-room checks

Compared against host GNU `dir` with `tests/extra-diff.sh` for deterministic layouts. Long-format and locale layout differences follow the `ls` triage in `docs/extra/DIFFERENTIAL.md`.
