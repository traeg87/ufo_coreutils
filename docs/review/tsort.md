# Review note: `tsort`

Source: `src/tsort.c` (135 lines). Reviewed: 2026-12-21.

## Findings

No confirmed bugs in this pass.

## Checked and accepted

- Tokens are split on any whitespace across lines read with `getline()`;
  tokens are interned in a dynamic node table with dynamic adjacency arrays.
- Tokens are paired in input order; an odd token count is diagnosed with
  status 1 and no ordering is printed.
- Nodes with indegree zero are emitted in table order; a cycle prints a
  diagnostic, stops, and exits 1.
- Read and write errors set status 1; final flush/error checked.

## Ordering algorithm

- Zero-indegree nodes are kept in a min-heap keyed by node index, so the
  emitted order is the same as picking the smallest ready index and the work is
  O((V+E) log V) instead of O(V^2).

## Not verified

- Very large graphs (memory and time); output order is not required beyond
  being a valid topological order.
