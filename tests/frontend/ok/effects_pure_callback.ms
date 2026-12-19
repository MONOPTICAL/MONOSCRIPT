// expect: ok
[i32]apply(@pure func<i32, i32>: f) @effects()
|   return f(12)

[i32]main() @effects()
|   return apply([i32](i32: x) -> x * x)
