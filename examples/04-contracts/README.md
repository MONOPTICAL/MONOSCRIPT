# 04. Check function contracts

Compare a runtime contract failure with two checks that MONOSAFE can perform before execution.

## Run

```bash
ms run main.ms
```

## Output

```text
clamp 100
stopped at 8: requires failed in append
```

## How it works

`clamp` requires ordered bounds and guarantees that its result lies between them. The compiler checks `@pure` on `clamp` and restricts `show` to `io.stdout`.

`append` requires space for one more item. Its postcondition compares the new length with `old(len(items)) + 1`. The ninth call fails the precondition, and `panic info` reports how many items fit.

## Try it

With a [MONOSAFE build](../../monosafe/README.md), check [proven.ms](proven.ms) and [broken.ms](broken.ms) separately.

```bash
ms --verify-strict proven.ms
ms --verify-strict broken.ms
```

The first check proves that `hash band 7` yields a valid index for an eight-element array. The second command fails as intended. The call to `percent` passes zero as `whole`, violating `requires whole > 0`. Change `total` to 10 and repeat the second check.

[All examples](../README.md) · [Source](main.ms) · [Contracts](../../LANGUAGE.md#function-contracts) · [Effects](../../LANGUAGE.md#effects)
