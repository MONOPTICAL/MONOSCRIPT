[i32]apply(func<i32, i32>: f)
|   return f(1)

[i32]forward(func<i32, i32>: op)
|   return apply(op)

[i32]positive(i32: x)
|   requires x > 0
|   return x

[i32]main()
|   return forward(positive)
