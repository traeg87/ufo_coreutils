# Performance measurements

This pass measures the streaming paths named in `PLAN.md` Phase 5: `cat`, `wc`,
`head`, `tail`, `cp`, `split`, and `sort`. Measurements are local development
numbers, not a guarantee on other hardware.

## Method

- Machine: Fedora Linux x86_64, 8 cores, gcc 16.2.1, glibc.
- Host reference: GNU coreutils 9.10.
- Input: one 32 MiB file (`line of text for benchmarking 0123456789\n` repeated)
  and one 200,000-line sort input.
- Each command runs 3 times; the table reports the fastest elapsed time in ms.
- Both sides discard stdout/stderr to `/dev/null` and run in the same shell and
  locale.

Reproduce with:

```sh
sh ./configure && WERROR=1 sh ./build.sh
python3 tests/bench.py 32
```

## Results (2026-12-20)

| Operation | Ours (ms) | Host (ms) | Ours / host |
| --- | ---: | ---: | ---: |
| `cat` 32 MiB | 4.00 | 4.63 | 0.86 |
| `wc -l -w -c` 32 MiB | 47.88 | 90.36 | 0.53 |
| `head -c 1M` | 0.88 | 1.01 | 0.88 |
| `tail -c 1M` | 0.60 | 0.91 | 0.67 |
| `cp` 32 MiB | 18.05 | 17.89 | 1.01 |
| `split -l 50000` 32 MiB | 40.76 | 25.34 | 1.61 |
| `sort` 200k lines | 415.90 | 146.93 | 2.83 |

## Changes made from this pass

- `split` originally issued one `write` per input line. On a 16 MiB test it took
  343 ms versus 16 ms for the host tool (about 22x slower). It now buffers output
  in 64 KiB blocks and flushes per output file. The same test takes about 20 ms
  (1.4x the host time).
- No other algorithmic problem was found. `sort` uses an in-memory `qsort` with
  `strcoll`; it is slower than GNU sort's optimized merge/radix path but remains in
  the same order of magnitude on the test input. No platform-specific fast path is
  added, as required by `PLAN.md`.
- `split` also now rejects a zero line or byte count, matching the host tools.
