# 03. Evaluate arithmetic expressions

Build an expression tree for integers, parentheses and four arithmetic operators, then evaluate it using floating-point arithmetic.

## Run

```bash
ms run main.ms
```

## Output

```text
2 + 3 * 4 = 14.0
(2 + 3) * 4 = 20.0
10 / 4 - 1 = 1.5
2 +    error: expected a number at 4
(1 + 2   error: expected )
7 7   error: unexpected symbol at 2
```

## How it works

`Parser.sum` calls `product`, which calls `atom`. This gives multiplication and division higher precedence than addition and subtraction. For `2 + 3 * 4` the parser builds this tree.

```text
    +
   / \
  2   *
     / \
    3   4
```

`Kind` distinguishes numbers from operations. A number has two empty `Option<Node>` fields. An operation has two children. `evaluate` visits both children and calls the function stored under the operator in a map. The final three inputs demonstrate parse errors.

## Try it

Add `"8 / 2 / 2"` to the input array. The parser groups the operations from the left, so the result is `2.0`.

[All examples](../README.md) · [Source](main.ms) · [Structs](../../LANGUAGE.md#structs) · [Option](../../LANGUAGE.md#late-fields-and-option) · [Lambdas](../../LANGUAGE.md#lambdas)
