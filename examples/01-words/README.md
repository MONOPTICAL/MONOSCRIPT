# 01. Count words

Count distinct words in a short text and print a bar chart of the three most frequent words.

## Run

```bash
ms run main.ms
```

## Output

```text
##### the 5
### saw 3
## cat 2
words: 8, long: 3, first long: bird
```

## How it works

1. Each line starting with `\\` contributes literal text to the input. `strings.split` separates lines and words.
2. `part |> clean |> strings.lower` removes punctuation and folds ASCII letters to lowercase. The compiler checks that `clean` is `@pure`.
3. `has(counts, word)` guards the lookup in a `map<string, i32>`. Reading an absent key would panic.
4. The program sorts the distinct counts in descending order. Map iteration preserves insertion order, so ties go to the word encountered first.

The last line counts distinct words. The lambda passed to `arrays.filter` captures `minimum`, which is 4.

## Try it

Change `TOP` to 4. Which word ties with `cat`, and why does it appear later?

[All examples](../README.md) · [Source](main.ms) · [Pipes](../../LANGUAGE.md#pipes) · [Lambdas](../../LANGUAGE.md#lambdas)
