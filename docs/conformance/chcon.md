# `chcon` implementation checklist

GNU profile utility. White-room sources: GNU coreutils manual (`chcon`) and host `chcon --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `chcon [OPTION]... CONTEXT FILE...` or field/reference forms.
- Options and operands: `--dereference`, `-h`, `-u`, `-r`, `-t`, `-l`, `--reference`, `-R`, `-v`, `-H`, `-L`, `-P`, and root-preservation options.
- Behavior: set `security.selinux` extended attributes with a full context, replaced fields, or a reference context; support recursion and symlink traversal modes; report missing operands and attribute errors with status 1.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | File-effect checks in tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Locale and environment | Implemented where applicable | SELinux xattr context; policy errors from kernel |

## Variations and limits

See `docs/extra/chcon.md`. Uses Linux extended attributes directly.
