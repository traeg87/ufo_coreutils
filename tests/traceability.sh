#!/bin/sh
# Requirement-group traceability check.
# Verifies that every utility in src/ and the "[" alias has a conformance
# checklist with the five groups, documented evidence, and a manual page.

set -u
ROOT=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$ROOT" || exit 1

fail=0
utilities=0
groups=0
for src in src/*.c; do
    u=$(basename "$src" .c)
    doc="docs/conformance/$u.md"
    if [ ! -f "$doc" ]; then
        echo "FAIL: missing $doc"
        fail=$((fail + 1))
        continue
    fi
    utilities=$((utilities + 1))
    for g in 'Options and operands' 'Standard output format' 'Exit statuses' 'Diagnostics and error paths' 'Locale and environment'; do
        if grep -q "^| $g |" "$doc"; then
            groups=$((groups + 1))
        else
            echo "FAIL: $doc missing group: $g"
            fail=$((fail + 1))
        fi
    done
    if grep -Eq 'not directly tested|Build check only|^built$' "$doc"; then
        echo "FAIL: $doc has a build-only placeholder"
        fail=$((fail + 1))
    fi
    man="man/$u.1"
    if [ ! -f "$man" ]; then
        echo "FAIL: missing $man"
        fail=$((fail + 1))
    fi
done

# "[" shares test.c but has its own checklist and manual page.
utilities=$((utilities + 1))
if [ ! -f docs/conformance/bracket.md ]; then
    echo "FAIL: missing docs/conformance/bracket.md"
    fail=$((fail + 1))
fi
if [ ! -f 'man/[.1' ]; then
    echo "FAIL: missing man/[.1"
    fail=$((fail + 1))
fi
for g in 'Options and operands' 'Standard output format' 'Exit statuses' 'Diagnostics and error paths' 'Locale and environment'; do
    if grep -q "^| $g |" docs/conformance/bracket.md; then
        groups=$((groups + 1))
    else
        echo "FAIL: bracket.md missing group: $g"
        fail=$((fail + 1))
    fi
done

if [ "$utilities" -ne 117 ]; then
    echo "FAIL: expected 117 utilities, found $utilities"
    fail=$((fail + 1))
fi
if [ "$groups" -ne 585 ]; then
    echo "FAIL: expected 585 requirement-group rows, found $groups"
    fail=$((fail + 1))
fi

printf 'traceability: %d utilities, %d requirement-group rows, %d failures\n' "$utilities" "$groups" "$fail"
[ "$fail" -eq 0 ]
