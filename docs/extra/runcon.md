# Spec sheet: `runcon`

- White-room sources: GNU coreutils manual (`runcon`) and host `runcon --help` text, plus Linux `/proc/self/attr` SELinux interfaces. Own words only; no reference source or tests read.
- Profile: GNU profile command; SELinux systems need a policy that allows the requested process transition.
- Synopsis: `runcon [CONTEXT COMMAND [ARG]...]` or `runcon [-u USER] [-r ROLE] [-t TYPE] [-l RANGE] COMMAND [ARG]...`
- Options and operands: `-c`/`--compute`, `-u`/`--user`, `-r`/`--role`, `-t`/`--type`, and `-l`/`--range`. With no CONTEXT and no COMMAND, print the current security context. With CONTEXT, execute COMMAND in that context. With field options, build a context from the current context and replace the selected fields.
- Behavior: read the current context from `/proc/self/attr/current`. Write the target context to `/proc/self/attr/exec`, then execute COMMAND with `execvp`. Invalid contexts fail with status 125. A missing command with a context operand fails with status 125. Command-not-found exits 127; other exec failures exit 126.
- Exit status: 0 or the command's status on success; 125 for runcon failures; 126 for a command that cannot be invoked; 127 for a command that cannot be found.
- Limits and portability: uses Linux proc SELinux attributes directly; no libselinux dependency. `-c` is accepted and uses the current field base without a full policy transition query.

## Black-room checks

Compared against host GNU `runcon` with `tests/extra-diff.sh` for current context, missing command, valid type, and invalid type behavior. Diagnostics are not byte-compared.
