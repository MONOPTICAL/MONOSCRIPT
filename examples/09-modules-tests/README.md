# 09. Split a bill and test a module

Import functions from a neighboring file, split an amount into integer cents and test that the shares add up.

## Run

```bash
ms run main.ms
```

## Output

```text
bill 100.00 EUR
  each pays 33.34
  each pays 33.33
  each pays 33.33
wrong input: expected 12.34, got a lot
```

## How it works

[money.ms](money.ms) defines two overloads of `show`. The import `money -> show : pretty` exposes them as `pretty`. The private helper `twoDigits` is visible to tests in the module.

`share` divides the total in cents and distributes the remainder one cent at a time. The first person receives the extra cent in this example.

## Try it

Run the five tests in the module.

```bash
ms test money.ms
```

```text
  ok    show_keeps_zeros
  ok    parse_round_trip
  ok    bad_text_is_an_error
  ok    share_loses_nothing
  ok    share_between_nobody_panics

5 passed, 0 failed
```

Remove `+ extra` from `share` and rerun the tests. `share_loses_nothing` should fail. The suite also uses `assert_err` for invalid input and `assert_panics` for a violated precondition.

[All examples](../README.md) · [Source](main.ms) · [Modules](../../LANGUAGE.md#modules) · [Testing](../../LANGUAGE.md#testing)
