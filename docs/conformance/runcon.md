# `runcon` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`runcon`) and host `runcon --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `runcon [CONTEXT COMMAND [ARG]...]` or field-option form.
- Options and operands: `-c`, `-u`, `-r`, `-t`, `-l`; CONTEXT and COMMAND operands.
- Behavior: print current context with no operands; set target context through `/proc/self/attr/exec`; exec command; use statuses 125, 126, and 127 for runcon, exec, and not-found failures.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | SELinux proc attributes; kernel validates context |

## Variations and limits

See `docs/extra/runcon.md`. `-c` is accepted without a policy transition query.
