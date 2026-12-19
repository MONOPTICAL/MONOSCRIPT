// expect-error: Contracts cannot call mutating or indirect functions
[i32]inspect(func: predicate(i32: x) -> i1)
|   requires predicate(1)
|   return 0
