# BOM Substitute Fit

Check whether workshop inventory can cover an entire production batch without double-counting a substitute used by more than one BOM line. Get a reviewable piece allocation or see which requirements compete for too little approved stock.

## Run the synthetic example

```sh
c++ -std=c++17 -O2 -Wall -Wextra -Wpedantic fit.cpp -o bom-substitute-fit
./bom-substitute-fit examples/workshop.plan 6
./bom-substitute-fit examples/workshop.plan 8  # intentionally exits 1
python3 test_cli.py ./bom-substitute-fit
```

The tabletop exhibit kit needs badges, display inserts, and stands. Acrylic can serve both badges and inserts. Six kits fit; eight kits are short four pieces even after combining the available approved substitutes.

## Input and output

Supply a text file containing one record per line; separate fields with spaces or tabs. Blank lines and lines starting with `#` are ignored.

| Record | Fields |
|---|---|
| `need` | Requirement ID and pieces per kit (at least 1) |
| `stock` | SKU ID and available pieces (zero allowed) |
| `allow` | Requirement ID and approved SKU ID (state original picks explicitly too) |

Identifiers are case-sensitive, at most 60 ASCII letters, digits, hyphens or underscores. Quantities and batch size are integers up to 1,000,000; up to 400 requirements, 400 SKUs, and 20,000 lines.

Tab-separated output starts with `summary BATCH REQUIRED ASSIGNED`. Each `allocate REQUIREMENT SKU PIECES` row is part of one maximum allocation. `short REQUIREMENT PIECES` and `unused SKU PIECES` rows show the remaining demand and stock. On a shortfall, `bottleneck_need` and `bottleneck_stock` rows list a group of requirements and the entirety of its approved stock; `bottleneck_total REQUIRED AVAILABLE` explains the squeeze independently of which particular requirement was short in this allocation.

Exit codes: 0 feasible; 1 insufficient stock; 2 malformed input or file error. Input is read-only, and output order is independent of input order.

## Scope

The solver uses integral maximum flow, not a per-line greedy pick. Every approval is one-for-one and all pieces of a SKU are interchangeable. The tool does not model lot restrictions, substitution ratios, cost, approval validity, or any across-line constraints beyond shared inventory. It reports maximum piece coverage, not a prioritized partial production plan. Verify approvals independently; do not use for safety-critical substitutions.

MIT licensed.
