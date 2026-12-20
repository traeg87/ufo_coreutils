# Conformance checklists

This directory holds one checklist per utility in scope. Each file:

- links to the POSIX.1-2024 utility page;
- paraphrases the implemented synopsis and options;
- lists verification evidence from `tests/run.sh`, host-tool comparisons, or
  notes that the utility is only covered by the build check;
- records known variations or limits.

These files are requirement-group checklists, not a line-by-line SHALL traceability
matrix. `tests/run.sh` now has direct tests for every utility (383 assertions), and
`CONFORMANCE.md` describes the overall verification status and the limits of what
has actually been checked.

There are 67 utility files in this directory (including `bracket.md` for `[`).
