// expect-error: 3: Collection literal cannot be an operand of ==, store it in a variable first
[i32]f(i32: x)
|   requires x == [1]
|   return x

[i32]main()
|   return f(1)
