#!/usr/bin/env python3
"""Compare streaming-path speed of our utilities with host tools.

Usage: python3 tests/bench.py [size_mb]
The dev benchmark is not part of the build and has no POSIX dependency.
"""
import os, subprocess, sys, tempfile, time, shutil

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(ROOT, "build", "bin")
SIZE_MB = int(sys.argv[1]) if len(sys.argv) > 1 else 32


def host(tool):
    for d in ("/usr/bin", "/bin"):
        p = os.path.join(d, tool)
        if os.access(p, os.X_OK):
            return p
    return None


def timed(cmd, repetitions=3, cwd=None):
    best = None
    for _ in range(repetitions):
        t0 = time.perf_counter()
        subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       cwd=cwd, check=False)
        dt = time.perf_counter() - t0
        if best is None or dt < best:
            best = dt
    return best


def main():
    td = tempfile.mkdtemp(prefix="ufo-bench.")
    try:
        src = os.path.join(td, "big")
        with open(src, "wb") as f:
            chunk = (b"line of text for benchmarking 0123456789\n" * 1000)
            for _ in range(SIZE_MB * 1024 * 1024 // len(chunk) + 1):
                f.write(chunk)
        size = os.path.getsize(src)
        lines = os.path.join(td, "lines")
        with open(src, "rb") as fi, open(lines, "wb") as fo:
            for i in range(200000):
                fo.write(b"key %08d value %d\n" % (200000 - i, i % 97))
        print(f"file: {size/1048576:.1f} MiB; sort input: 200000 lines")
        print(f"{'operation':28s} {'ours_ms':>9s} {'host_ms':>9s} {'ratio':>7s}")
        cases = [
            ("cat", [BIN + "/cat", src], ["cat", src]),
            ("wc -lwc", [BIN + "/wc", "-l", "-w", "-c", src], ["wc", "-l", "-w", "-c", src]),
            ("head -c 1M", [BIN + "/head", "-c", "1048576", src], ["head", "-c", "1048576", src]),
            ("tail -c 1M", [BIN + "/tail", "-c", "1048576", src], ["tail", "-c", "1048576", src]),
        ]
        for name, our, ref in cases:
            ho = host(ref[0])
            t_our = timed(our)
            t_ref = timed([ho] + ref[1:]) if ho else float("nan")
            ratio = t_our / t_ref if ho and t_ref else float("nan")
            print(f"{name:28s} {t_our*1000:9.2f} {t_ref*1000:9.2f} {ratio:7.2f}")

        # cp, split, sort need separate destination directories.
        for name, our_args, ref_bin, ref_args, cleanup in [
            ("cp file", [BIN + "/cp", src, td + "/cp_ours"], "cp", [src, td + "/cp_ref"], ["cp_ours", "cp_ref"]),
            ("split -l 50000", [BIN + "/split", "-l", "50000", src, td + "/sp_ours-"], "split", ["-l", "50000", src, td + "/sp_ref-"], []),
            ("sort 200k lines", [BIN + "/sort", lines], "sort", [lines], []),
        ]:
            ho = host(ref_bin)
            t_our = timed(our_args)
            t_ref = timed([ho] + ref_args) if ho else float("nan")
            ratio = t_our / t_ref if ho and t_ref else float("nan")
            print(f"{name:28s} {t_our*1000:9.2f} {t_ref*1000:9.2f} {ratio:7.2f}")
            for prefix in ("cp_", "sp_"):
                for f in os.listdir(td):
                    if f.startswith(prefix):
                        os.unlink(os.path.join(td, f))
    finally:
        shutil.rmtree(td, ignore_errors=True)


if __name__ == "__main__":
    main()
