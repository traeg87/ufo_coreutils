# Review note: `cksum`

Source: `src/cksum.c` (100 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- CRC-32 uses the POSIX polynomial `0x04c11db7`, shifts bytes explicitly (no
  type punning), and appends the file length low octet first before final
  complement; the table is built at startup.
- Reads use a 64 KiB buffer with `EINTR` retry; open/read/close errors set
  status 1; `--` is accepted.
- Output is `crc size` (plus name for named operands); final flush/error
  checked.

## Not verified

- Files larger than 4 GiB were not hashed here (the length loop is byte-shift
  based and correct by construction).
