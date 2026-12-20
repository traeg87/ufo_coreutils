# `expr` conformance checklist

POSIX.1-2024 reference: <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/expr.html>

This is a group-level checklist, not a line-by-line SHALL traceability matrix.

## Implemented interface

- Paraphrased synopsis: `expr operand...`
- Options: None; operators include | & = > >= < <= != + - * / % : and string match.
- Operands and behavior: Operands are parsed with the POSIX expression grammar.

## Verification

| Requirement group | Status | Evidence |
| --- | --- | --- |
| Options and operands | Implemented; smoke-tested | expr arith, expr colon, expr zero status |
| Standard output format | Implemented; smoke-tested | expr arith, expr colon, expr zero status |
| Exit statuses | Implemented; smoke-tested | expr arith, expr colon, expr zero status |
| Diagnostics and error paths | Implemented | Code review; wording is implementation-defined. |
| Locale and environment | Implemented where applicable | Setlocale is called by locale-sensitive utilities; not tested in every locale. |

## Variations and limits

None beyond POSIX-permitted choices noted in DECISIONS.md.
