// expect-error: Variable not found: limit
// Contracts follow the @pure rules: a mutable global is not visible there.
i32 limit = 10

[i32]bump(i32: x)
|   requires x < limit
|   return x + 1

[i32]main()
|   return bump(1)
