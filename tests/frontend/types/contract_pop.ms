// expect-error: Contracts cannot call mutating or indirect functions
[void]inspect(array<i32>: a)
|   requires pop(a) == 1
|   return
