# Spec sheet: `chcon`

- White-room sources: GNU coreutils manual (`chcon`) and host `chcon --help` text, plus Linux SELinux extended attribute behavior. Own words only; no reference source or tests read.
- Profile: GNU profile command; SELinux systems need a security policy that allows context changes.
- Synopsis: `chcon [OPTION]... CONTEXT FILE...`, `chcon [OPTION]... [-u USER] [-r ROLE] [-t TYPE] [-l RANGE] FILE...`, or `chcon [OPTION]... --reference=RFILE FILE...`
- Options and operands: `--dereference`, `-h`/`--no-dereference`, `-u`/`--user`, `-r`/`--role`, `-t`/`--type`, `-l`/`--range`, `--reference`, `-R`/`--recursive`, `-v`/`--verbose`, `-H`, `-L`, `-P`, and root-preservation options. Context operands or files are required.
- Behavior: set the `security.selinux` extended attribute on each file. With a full CONTEXT, use that context. With user/role/type/range options, read the current context and replace the selected fields. With `--reference`, copy the reference file context before applying field changes. Recursion applies to directory entries; `-H`, `-L`, and `-P` choose symlink traversal.
- Exit status: 0 on success, 1 on usage, lookup, context, or attribute errors.
- Limits and portability: uses Linux extended attributes directly; no libselinux dependency. Systemd and SELinux policy validation are done by the kernel.

## Black-room checks

Compared against host GNU `chcon` with `tests/extra-diff.sh` for type changes, reference copies, and missing operands. Diagnostics are not byte-compared.
