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

## Results (2026-12-22)

| Operation | Ours (ms) | Host (ms) | Ours / host |
| --- | ---: | ---: | ---: |
| `cat` 32 MiB | 4.55 | 4.34 | 1.05 |
| `wc -l -w -c` 32 MiB | 44.16 | 93.56 | 0.47 |
| `head -c 1M` | 0.82 | 0.91 | 0.90 |
| `tail -c 1M` | 0.70 | 0.81 | 0.87 |
| `cp` 32 MiB | 17.76 | 22.84 | 0.78 |
| `split -l 50000` 32 MiB | 38.55 | 26.33 | 1.46 |
| `sort` 200k lines | 255.97 | 148.51 | 1.72 |

A repeat 32 MiB run after the Phase 3 and Phase 4 changes gave: `cat` 1.00x,
`wc` 0.52x, `head` 1.04x, `tail` 0.78x, `cp` 0.97x, `split` 1.34x, and `sort`
1.83x. All measured paths stay under the 2x target.

Earlier results (2026-12-20) had `sort` at 415.90 ms (2.83x host).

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
- `sort` now avoids key filtering allocations for plain whole-line compares and
  uses a byte comparison in C and C.UTF-8 collation. The 200k-line test moved
  from 415.90 ms to 255.97 ms (1.72x host, under the 2x target). Other paths in
  the table are within the target.
