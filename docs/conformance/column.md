# `column` implementation checklist

BSD-profile utility, built in all profiles. White-room sources: FreeBSD/base column(1) manual, POSIX shell conventions, and host `column --help` text. No reference source was read.

## Implemented interface

- Paraphrased synopsis: `column [-t] [-s sep] [-o sep] [-c width] [-x] [file]`
- Options: -t, -s sep, -o sep, -c width, -x, -L, --help, --version.
- Behavior: Format input into columns. With -t, split rows into a table and pad columns. Options: -t table, -s input separator, -o output separator, -c width, -x fill rows, -L keep empty lines.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Standard output format | Implemented; tested | tests/dropin.sh and tests/extra-diff.sh |
| Exit statuses | Implemented; tested | tests/dropin.sh |
| Diagnostics and error paths | Implemented; tested | tests/dropin.sh |
| Locale and environment | Implemented where applicable | environment variables noted in docs/extra/column.md |

## Variations and limits

See `docs/extra/column.md`. Table mode and list mode match host column for simple input, including tab-stop column layout, fill rows, output separators, and empty-line handling with `-L`. Advanced util-linux table options (JSON, column hiding, wrapping, tree) are not implemented.
