[i32]apply(func<i32, i32>: f)
|   return f(0)

[i32]positive(i32: x)
|   requires x > 0
|   return x

[i32]main()
|   apply([i32](i32: x) -> x)
|   return apply(positive)
