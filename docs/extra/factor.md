# Spec sheet: `factor`

- White-room sources: GNU coreutils manual (`factor`) and host `factor --help` text. Own words only; no reference source or tests read.
- Profile: GNU profile command; also present in FreeBSD base with the same purpose.
- Synopsis: `factor [OPTION]... [NUMBER]...`
- Options and operands: `-h`/`--exponents` print repeated prime factors as `p^e` when the exponent is above one. Numbers come from operands, or from whitespace-separated tokens on standard input when no operand is given.
- Behavior: factor each nonnegative integer up to 2^64-1 into prime factors in ascending order. Print `N: p1 p2 ...` for each number. Print `N:` with no factors for 0 and 1. An invalid token is reported and processing continues with status 1.
- Exit status: 0 on success, 1 for a bad token, usage error, or runtime error.
- Limits and portability: deterministic Miller-Rabin primality test for 64-bit values and Pollard rho factorization with small-prime trial division. Uses portable 64-bit modular arithmetic.

## Black-room checks

Compared against host GNU `factor` with `tests/extra-diff.sh` and direct checks for 0, 1, primes, composites, and 64-bit boundary values. Diagnostics are not byte-compared; status and stdout are checked.
