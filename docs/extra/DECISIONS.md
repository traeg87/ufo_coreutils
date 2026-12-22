# Extra utilities: decisions

- Scope: GNU coreutils utilities also present in the FreeBSD base system.
- White room: specifications come from GNU manuals, FreeBSD manual pages, and published hash standards (RFC 1321, FIPS 180-4). Reference source and tests are not read.
- Black room: `tests/extra-diff.sh` compares stdout bytes, status, and file effects against host GNU tools; differences are triaged in `DIFFERENTIAL.md`.

## Interface choices

- GNU option meaning and default output are used when GNU and BSD conflict.
- `groups` and `whoami` reuse the `id` user/group lookup rules.
- `users` reads `utmpx` with the same platform fallbacks as `who`.
- `sum` uses the BSD 16-bit checksum by default and System V checksum with `-s`.
- Digest sums share `lib/hash.c` and `lib/hashsum.c`; check mode accepts GNU `hex  name` and `hex *name` lines.
- `fmt` implements paragraph filling, `-w`, `-g`, `-s`, `-p` (prefix stripped and reattached), `-c` (crown margin), `-t` (tagged paragraph), and `-u` (uniform spacing). Default goal is 14/15 of width rounded down. It uses the GNU `fmt` backward dynamic-programming cost model: line cost, short-line cost, ragged-line cost against the next line, and sentence, punctuation, widow, orphan, and parenthesis adjustments. Ties keep the shorter earlier line. Default output keeps same-line input spacing; joined lines use two spaces after sentence-ending punctuation. `-w 0` puts one word per line. Long words are not split. `-b` is rejected, matching GNU `fmt`.
- `stat -f` uses GNU meaning (file system status); BSD `-f FORMAT` is not accepted because it collides with GNU `-f`.
- `install -s` calls the host `strip` program and fails when it is missing or fails.
- `stdbuf` uses a small preload library (`build/libstdbuf.so`) built next to the binaries; if the platform cannot build or load it, the command reports an error and exits 125.
- `seq` uses integer arithmetic for integer operands and decimal formatting based on operand decimal places for floating operands; `-f` passes the value as a C `double`, matching GNU's accepted conversions.
