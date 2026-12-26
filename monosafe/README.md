# MONOSAFE

MONOSAFE checks selected contracts and runtime operations before a MONOSCRIPT program runs. It uses control flow, data dependencies and Z3 to reason about the paths that reach each operation. Runtime checks remain enabled.

## Run

From the repository root, use a compiler built with MONOSAFE. The first command checks a valid lookup. The second demonstrates a failing precondition and should exit with an error.

```bash
ms --verify-strict --verbose examples/04-contracts/proven.ms
ms --verify-strict examples/04-contracts/broken.ms
```

| Command | Behavior |
|---|---|
| `ms --verify FILE` | Reject a definite violation and warn about possible violations. |
| `ms --verify-strict FILE` | Also reject possible violations and unresolved checks. |
| `ms --verify run FILE` | Analyze before running through the JIT. |
| `ms --verify --compile app FILE` | Analyze before building a native executable. |

Add `--verbose` before the file for individual findings, effect summaries and graph statistics. Add `--timings` to see time spent in each stage.

## Output

For [proven.ms](../examples/04-contracts/proven.ms), the postcondition on `slot` bounds its result between 0 and 7. That fact also proves the array access in `lookup`.

```text
note: MONOSAFE: 2 proven, 0 possible violations, 0 unknown (runtime contracts retained)
```

| Finding | Interpretation |
|---|---|
| Proven | The property holds on the modeled path. |
| Contract violation or safety violation | A reachable modeled path leads to a definite failure. |
| Possible violation | The assumptions allow a counterexample. Check the reported inputs and the caller's preconditions. |
| Unresolved | An expression, external operation or solver limit prevented a conclusion. |
| Caught contract panic | A handler covers the failure. Verbose mode shows it separately. |

Counts refer to checks along paths. A summary of zero checks gives no evidence about the safety of an operation. Even a successful strict check covers only the properties the analyzer modeled.

## How it works

- **Contracts.** The analyzer checks `requires` at calls and `ensures` on normal returns. Callers can use postconditions over `result`, parameters, fields and snapshots such as `old(len(items))`. A leading guard that panics on invalid input can impose a precondition on callers.
- **Collections and values.** Checks include array bounds, map key presence, key changes and array length changes during iteration, reads of `late` fields and access to `result.value`. A write or a call that can change a relevant field may invalidate an earlier guard. A guard on an element, such as `if a[i] != 0`, holds until something may write to an array. A global array keeps the length of its literal if nothing in the program shortens or replaces it.
- **Arithmetic.** Checks include zero divisors, signed division overflow, shift counts, negative integer exponents and the range of float-to-integer casts.
- **Loops and calls.** The analyzer derives bounds for some counters, sums and array lengths that grow by a fixed amount per turn, then proves them by induction. It follows effects through calls. For indirect calls it may need to consider multiple possible targets. A callback with preconditions can prevent a proof.
- **Tests.** An assertion failure inside an `@test` is handled by the test runner. Other operations in the test, such as indexing and division, can still generate findings.

## Limits

The analyzer models selected native operations, including allocation and release, memory copies, comparisons, substring search, socket buffers, `strlen`, `gmtime_r` and `qsort`. A comparison function may read the two elements it gets when only `qsort` calls it and it changes nothing. Its model of a successful `getaddrinfo` call tracks the returned list until `freeaddrinfo` while the addresses stay in local variables. Arbitrary foreign code and pointer lifetimes can fall outside the model. Native memory accesses have no automatic bounds checks.

Strict mode says nothing about closed channels, recursion depth, endless loops, leaks, reads of uninitialized native memory and `a + b` that builds a string over 2 GB. [Probes](../tests/monosafe/probes) marked `strict молчит` show the first five.

A timeout can leave a valid program unresolved. Use `--verbose` to identify the exact expression. Check the relevant guard and any intervening mutations before adding a contract. The [design notes](PROVEN.md) describe proposed features separately from the implemented flags.

## Build and test

Install the Z3 development files before configuring the [compiler](../README.md#build-from-source). CMake enables MONOSAFE when Z3 is available. On Windows take Z3 from its [releases](https://github.com/Z3Prover/z3/releases/tag/z3-4.13.3) and pass `-DZ3_LIBRARY=…/bin/libz3.dll -DZ3_INCLUDE_DIR=…/include`: the MSYS2 package 4.16.0 calculates some 32-bit values wrong, and MONOSAFE refuses to work with it. Use `-DMS_MONOSAFE=OFF` to omit it or `-DMS_REQUIRE_SOUFFLE=ON` to require the optional Soufflé backend.

```bash
cmake -S . -B build -DMS_MONOSAFE=ON
cmake --build build
ctest --test-dir build -R monosafe --output-on-failure
```

[Language guide](../LANGUAGE.md#function-contracts) · [Contract example](../examples/04-contracts/README.md) · [Regression cases](../tests/monosafe)
